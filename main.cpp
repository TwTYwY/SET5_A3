#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <unordered_set>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>

class RandomStreamGen {
private:
    std::string charset = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
    std::mt19937 generator;
    std::uniform_int_distribution<int> charDist;
    std::uniform_int_distribution<int> lengthDist;

public:
    RandomStreamGen(unsigned int seed = std::chrono::system_clock::now().time_since_epoch().count())
        : generator(seed), charDist(0, charset.size() - 1), lengthDist(1, 30) {}

    std::string generateString() {
        int length = lengthDist(generator);
        std::string result;
        result.reserve(length);

        for (int i = 0; i < length; ++i) {
            result.push_back(charset[charDist(generator)]);
        }
        return result;
    }

    std::vector<std::string> generateStream(int64_t size) {
        std::vector<std::string> stream;
        stream.reserve(size);

        for (int64_t i = 0; i < size; ++i) {
            stream.push_back(generateString());
        }
        return stream;
    }

    std::vector<std::vector<std::string>> splitStream(const std::vector<std::string>& stream,
                                                     const std::vector<double>& percentages) {
        std::vector<std::vector<std::string>> result;
        result.reserve(percentages.size());

        for (double p : percentages) {
            int64_t size = static_cast<int64_t>(stream.size() * p / 100.0);
            std::vector<std::string> part(stream.begin(), stream.begin() + size);
            result.push_back(part);
        }

        return result;
    }
};

class HashFuncGen {
private:
    uint64_t seed1;
    uint64_t seed2;

public:
    HashFuncGen(uint64_t s1 = 0x9e3779b97f4a7c15, uint64_t s2 = 0xbf58476d1ce4e5b9)
        : seed1(s1), seed2(s2) {}

    uint32_t hash(const std::string& str) {
        uint64_t hash = seed1;

        for (char c : str) {
            hash ^= static_cast<uint64_t>(c);
            hash *= seed2;
            hash ^= hash >> 31;
        }

        hash ^= hash >> 33;
        hash *= 0xff51afd7ed558ccd;
        hash ^= hash >> 33;
        hash *= 0xc4ceb9fe1a85ec53;
        hash ^= hash >> 33;

        return static_cast<uint32_t>(hash);
    }

    uint32_t hash2(const std::string& str) {
        uint32_t h = 2166136261U;

        for (char c : str) {
            h ^= static_cast<uint32_t>(c);
            h *= 16777619U;
        }

        return h;
    }
};

class HyperLogLog {
private:
    int B;
    int m;
    std::vector<uint8_t> registers;
    double alpha;

    double getAlpha() {
        if (m == 16) return 0.673;
        if (m == 32) return 0.697;
        if (m == 64) return 0.709;
        return 0.7213 / (1.0 + 1.079 / m);
    }

    int countLeadingZeros(uint32_t value, int maxBits) {
        int count = 1;
        uint32_t mask = 1U << (maxBits - 1);

        while ((value & mask) == 0 && count <= maxBits) {
            mask >>= 1;
            ++count;
        }

        return count;
    }

public:
    HyperLogLog(int b = 10) : B(b) {
        m = 1 << B;
        registers.resize(m, 0);
        alpha = getAlpha();
    }

    void reset() {
        std::fill(registers.begin(), registers.end(), 0);
    }

    void add(const std::string& element, HashFuncGen& hasher) {
        uint32_t hashValue = hasher.hash(element);
        int j = hashValue >> (32 - B);
        int w = hashValue & ((1U << (32 - B)) - 1);

        int rho = countLeadingZeros(w, 32 - B);

        if (rho > registers[j]) {
            registers[j] = rho;
        }
    }

    void addBatch(const std::vector<std::string>& elements, HashFuncGen& hasher) {
        for (const auto& elem : elements) {
            add(elem, hasher);
        }
    }

    double estimate() {
        double sum = 0.0;
        int zeroCount = 0;

        for (int i = 0; i < m; ++i) {
            if (registers[i] == 0) {
                ++zeroCount;
            }
            sum += 1.0 / (1ULL << registers[i]);
        }

        double estimate = alpha * m * m / sum;

        if (estimate <= 2.5 * m) {
            if (zeroCount > 0) {
                estimate = m * std::log(static_cast<double>(m) / zeroCount);
            }
        } else if (estimate > (1.0 / 30.0) * (1ULL << 32)) {
            estimate = -1.0 * (1ULL << 32) * std::log(1.0 - estimate / (1ULL << 32));
        }

        return estimate;
    }

    int getMemoryUsage() const {
        return m * sizeof(uint8_t);
    }
};

class ExactCounter {
public:
    static int64_t countUnique(const std::vector<std::string>& stream) {
        std::unordered_set<std::string> uniqueSet;
        for (const auto& elem : stream) {
            uniqueSet.insert(elem);
        }
        return uniqueSet.size();
    }
};

struct TestResult {
    double percentage;
    int64_t exactCount;
    double estimate;
    double error;
    double relativeError;
};

class ExperimentRunner {
private:
    RandomStreamGen streamGen;
    HashFuncGen hasher;
    int B;

public:
    ExperimentRunner(int b = 10) : B(b) {}

    std::vector<TestResult> runExperiment(int64_t streamSize,
                                         const std::vector<double>& percentages) {
        std::vector<TestResult> results;

        auto fullStream = streamGen.generateStream(streamSize);
        auto streamParts = streamGen.splitStream(fullStream, percentages);

        HyperLogLog hll(B);

        for (size_t i = 0; i < streamParts.size(); ++i) {
            hll.reset();
            hll.addBatch(streamParts[i], hasher);

            int64_t exact = ExactCounter::countUnique(streamParts[i]);
            double estimate = hll.estimate();

            TestResult result;
            result.percentage = percentages[i];
            result.exactCount = exact;
            result.estimate = estimate;
            result.error = std::abs(estimate - exact);
            result.relativeError = result.error / exact;

            results.push_back(result);
        }

        return results;
    }

    std::vector<double> calculateStatistics(const std::vector<TestResult>& results) {
        double sumEstimate = 0.0;
        double sumSquaredDiff = 0.0;
        int n = results.size();

        for (const auto& res : results) {
            sumEstimate += res.estimate;
        }
        double mean = sumEstimate / n;

        for (const auto& res : results) {
            sumSquaredDiff += (res.estimate - mean) * (res.estimate - mean);
        }
        double stddev = std::sqrt(sumSquaredDiff / n);

        return {mean, stddev};
    }

    void exportResultsToCSV(const std::vector<TestResult>& results,
                           const std::string& filename) {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error opening file: " << filename << std::endl;
            return;
        }

        file << "Percentage,ExactCount,Estimate,Error,RelativeError\n";
        for (const auto& res : results) {
            file << res.percentage << ","
                 << res.exactCount << ","
                 << std::fixed << std::setprecision(2) << res.estimate << ","
                 << res.error << ","
                 << res.relativeError << "\n";
        }

        file.close();
    }
};

void runMultipleExperiments() {
    std::vector<int64_t> streamSizes = {10000, 50000, 100000};
    std::vector<double> percentages = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100};

    for (int B : {8, 10, 12}) {
        std::cout << "\nTesting with B = " << B << " (m = " << (1 << B) << ")\n";
        std::cout << "========================================\n";

        ExperimentRunner runner(B);

        for (int64_t size : streamSizes) {
            std::cout << "\nStream size: " << size << "\n";
            std::cout << "----------------------------------------\n";

            auto results = runner.runExperiment(size, percentages);
            auto stats = runner.calculateStatistics(results);

            std::cout << "Mean estimate: " << stats[0] << "\n";
            std::cout << "Std deviation: " << stats[1] << "\n";
            std::cout << "Theoretical error (1.04/sqrt(m)): " << (1.04 / std::sqrt(1 << B)) * 100 << "%\n";
            std::cout << "Theoretical error (1.30/sqrt(m)): " << (1.30 / std::sqrt(1 << B)) * 100 << "%\n";

            std::string filename = "results_B" + std::to_string(B) +
                                 "_size" + std::to_string(size) + ".csv";
            runner.exportResultsToCSV(results, filename);

            double avgRelativeError = 0.0;
            for (const auto& res : results) {
                avgRelativeError += res.relativeError;
            }
            avgRelativeError /= results.size();

            std::cout << "Average relative error: " << avgRelativeError * 100 << "%\n";
        }
    }
}

int main() {
    std::cout << "HyperLogLog Algorithm Analysis\n";
    std::cout << "==============================\n\n";

    runMultipleExperiments();

    std::cout << "\nResults have been exported to CSV files.\n";
    std::cout << "Use plot.py to visualize the results.\n";

    return 0;
}