import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
import glob
import os

def read_results(pattern):
    files = glob.glob(pattern)
    all_data = []

    for file in files:
        df = pd.read_csv(file)
        filename = os.path.basename(file)
        parts = filename.replace('.csv', '').split('_')
        B = int(parts[1][1:])
        size = int(parts[2][4:])
        df['B'] = B
        df['StreamSize'] = size
        all_data.append(df)

    return pd.concat(all_data, ignore_index=True)

def plot_graph1_comparison(df, B, stream_size):
    subset = df[(df['B'] == B) & (df['StreamSize'] == stream_size)]

    plt.figure(figsize=(12, 6))

    plt.plot(subset['Percentage'], subset['ExactCount'], 'b-', linewidth=3, label='Точное значение $F_t^0$')
    plt.plot(subset['Percentage'], subset['Estimate'], 'r--', linewidth=2, label='Оценка $N_t$ (HyperLogLog)')

    plt.xlabel('Обработанная часть потока (%)', fontsize=12)
    plt.ylabel('Количество уникальных элементов', fontsize=12)
    plt.title(f'Сравнение точного значения и оценки HyperLogLog\nB={B}, Размер потока={stream_size}', fontsize=14, pad=20)

    plt.legend(loc='upper left', fontsize=11)
    plt.grid(True, alpha=0.3)
    plt.xticks(subset['Percentage'], fontsize=10)
    plt.yticks(fontsize=10)

    plt.tight_layout()
    plt.savefig(f'graph1_B{B}_size{stream_size}.png', dpi=150, bbox_inches='tight')
    plt.show()

def plot_graph2_statistics(df, B, stream_size):
    subset = df[(df['B'] == B) & (df['StreamSize'] == stream_size)]

    expected_values = subset['Estimate'].values
    std_values = subset.groupby('Percentage')['Estimate'].std()

    mean_estimate = expected_values.mean()

    plt.figure(figsize=(12, 6))

    plt.fill_between(subset['Percentage'],
                     mean_estimate - std_values,
                     mean_estimate + std_values,
                     alpha=0.3, color='blue', label='Область неопределенности $\mathbb{E}(N_t) \pm \sigma_{N_t}$')

    plt.axhline(y=mean_estimate, color='red', linestyle='-', linewidth=3,
                label=f'Математическое ожидание $\mathbb{{E}}(N_t) = {mean_estimate:.1f}$')

    plt.plot(subset['Percentage'], expected_values, 'go-', linewidth=1, markersize=6, label='Оценки $N_t$')

    plt.xlabel('Обработанная часть потока (%)', fontsize=12)
    plt.ylabel('Оценка количества уникальных элементов', fontsize=12)
    plt.title(f'Статистики оценки HyperLogLog\nB={B}, Размер потока={stream_size}', fontsize=14, pad=20)

    plt.legend(loc='upper left', fontsize=11)
    plt.grid(True, alpha=0.3)
    plt.xticks(subset['Percentage'], fontsize=10)
    plt.yticks(fontsize=10)

    if len(subset) > 0:
        y_min = min(min(expected_values), mean_estimate - std_values.max()) * 0.95
        y_max = max(max(expected_values), mean_estimate + std_values.max()) * 1.05
        plt.ylim(y_min, y_max)

    plt.tight_layout()
    plt.savefig(f'graph2_B{B}_size{stream_size}.png', dpi=150, bbox_inches='tight')
    plt.show()

def main():
    print("Загрузка результатов экспериментов...")
    df = read_results('results_B*_size*.csv')

    if df.empty:
        print("Ошибка: CSV файлы с результатами не найдены.")
        print("Сначала запустите main.cpp для генерации данных.")
        return

    print("\nДоступные конфигурации:")
    configs = []
    for B in df['B'].unique():
        for size in df[df['B'] == B]['StreamSize'].unique():
            configs.append((B, size))
            print(f"  B={B}, Размер потока={size}")

    print("\nГенерация графиков...")

    for B, size in configs:
        if len(df[(df['B'] == B) & (df['StreamSize'] == size)]) > 0:
            print(f"\nСоздание графиков для B={B}, размер потока={size}")

            print(f"  1. График сравнения оценки и точного значения...")
            plot_graph1_comparison(df, B, size)

            print(f"  2. График статистик оценки с областью неопределенности...")
            plot_graph2_statistics(df, B, size)

    print("\nГрафики сохранены в формате PNG.")
    print("Названия файлов:")
    print("  graph1_B{X}_size{Y}.png - график сравнения")
    print("  graph2_B{X}_size{Y}.png - график статистик")

if __name__ == "__main__":
    main()