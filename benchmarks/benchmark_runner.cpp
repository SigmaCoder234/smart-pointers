// Нагрузочные тесты: сколько времени и памяти стоит обслуживание умных указателей по сравнению с обычными
// std::unique_ptr и std::shared_ptr нужны только для сравнения.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "ShrdPtr.hpp"
#include "UnqPtr.hpp"

// Размер запрошенного блока хранится перед данными; служебные байты в замер не входят.
namespace {
constexpr std::size_t kHeaderSize = alignof(std::max_align_t);
static_assert(kHeaderSize >= sizeof(std::size_t));

long long currentBytes = 0;
long long peakBytes = 0;
long long allocationCount = 0;
}

void* operator new(std::size_t size) {
    if (size > std::numeric_limits<std::size_t>::max() - kHeaderSize) throw std::bad_alloc();
    void* block = std::malloc(size + kHeaderSize);
    if (block == nullptr) throw std::bad_alloc();

    *static_cast<std::size_t*>(block) = size;
    currentBytes += static_cast<long long>(size);
    peakBytes = std::max(peakBytes, currentBytes);
    ++allocationCount;
    return static_cast<char*>(block) + kHeaderSize;
}

void operator delete(void* memory) noexcept {
    if (memory == nullptr) return;

    void* block = static_cast<char*>(memory) - kHeaderSize;
    currentBytes -= static_cast<long long>(*static_cast<std::size_t*>(block));
    std::free(block);
}

void operator delete(void* memory, std::size_t) noexcept { operator delete(memory); }

// ----- Защита от оптимизатора -----
// Передаётся адрес самого указателя, чтобы компилятору был «виден» и счётчик (escape.cpp).
void Escape(const void* object);

namespace {

volatile long long sinkValue = 0; // Запись в volatile нельзя выбросить.

// ----- Сценарий 1: создать и удалить один объект, n раз -----
void CreateRaw(long long n) {
    for (long long i = 0; i < n; ++i) {
        int* pointer = new int(static_cast<int>(i));
        Escape(&pointer);
        delete pointer;
    }
}

template<class Ptr>
void Create(long long n) {
    for (long long i = 0; i < n; ++i) {
        Ptr pointer(new int(static_cast<int>(i)));
        Escape(&pointer);
    }
}

// ----- Сценарий 2: скопировать указатель, n раз -----
void CopyRaw(long long n) {
    int* original = new int(7);
    for (long long i = 0; i < n; ++i) {
        int* copy = original;
        Escape(&copy);
    }
    delete original;
}

template<class Ptr>
void Copy(long long n) {
    Ptr original(new int(7));
    for (long long i = 0; i < n; ++i) {
        Ptr copy(original);
        Escape(&copy);
    }
}

// ----- Сценарий 3: n объектов живут одновременно, все читаются и удаляются -----
void HoldRaw(long long n) {
    std::vector<int*> owners(static_cast<std::size_t>(n));
    try {
        for (long long i = 0; i < n; ++i) owners[i] = new int(static_cast<int>(i));
    } catch (...) {
        for (int* owner : owners) delete owner;
        throw;
    }

    long long sum = 0;
    for (int* owner : owners) sum += *owner;
    sinkValue = sum;

    for (int* owner : owners) delete owner;
}

template<class Ptr>
void Hold(long long n) {
    std::vector<Ptr> owners(static_cast<std::size_t>(n));
    for (long long i = 0; i < n; ++i) owners[i] = Ptr(new int(static_cast<int>(i)));

    long long sum = 0;
    for (const Ptr& owner : owners) sum += *owner;
    sinkValue = sum;
}

// ----- Измерение и отчёт -----
struct Row {
    std::string scenario;
    std::string variant;
    long long n;
    double nsPerOperation;
    double bytesPerObject;
    double allocationsPerOperation;
};

// Малые N повторяются, чтобы замер не тонул в погрешности таймера.
constexpr long long kMinOperations = 2'000'000;
constexpr long long kRetryLimit = 10'000'000;

void PrintHeader() {
    std::cout << std::left << std::setw(9) << "scenario" << std::setw(12) << "variant" << std::right
              << std::setw(11) << "N" << std::setw(11) << "ns/op" << std::setw(13) << "bytes/obj"
              << std::setw(12) << "allocs/op" << '\n';
}

void PrintRow(const Row& row) {
    std::cout << std::left << std::setw(9) << row.scenario << std::setw(12) << row.variant
              << std::right << std::setw(11) << row.n << std::fixed << std::setw(11)
              << std::setprecision(2) << row.nsPerOperation << std::setw(13) << row.bytesPerObject
              << std::setw(12) << row.allocationsPerOperation << std::endl;
}

template<class Scenario>
Row Measure(const std::string& scenario, const std::string& variant, long long n, Scenario run,
            long long minOperations = kMinOperations) {
    const long long repeats = std::max(1LL, minOperations / n);
    const long long baselineBytes = currentBytes;
    peakBytes = currentBytes;
    allocationCount = 0;

    // Берём лучшую из нескольких попыток: посторонняя нагрузка только замедляет замер.
    const int attempts = n <= kRetryLimit ? 3 : 1;
    double bestNanoseconds = std::numeric_limits<double>::infinity();
    for (int attempt = 0; attempt < attempts; ++attempt) {
        const auto start = std::chrono::steady_clock::now();
        for (long long r = 0; r < repeats; ++r) run(n);
        const auto finish = std::chrono::steady_clock::now();
        bestNanoseconds = std::min(
            bestNanoseconds, std::chrono::duration<double, std::nano>(finish - start).count());
    }

    const double operations = static_cast<double>(n) * static_cast<double>(repeats);
    Row row{scenario,
            variant,
            n,
            bestNanoseconds / operations,
            static_cast<double>(peakBytes - baselineBytes) / static_cast<double>(n),
            static_cast<double>(allocationCount) / (operations * attempts)};
    PrintRow(row);
    return row;
}

void WriteCsv(const std::vector<Row>& rows, const std::filesystem::path& path) {
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(path);
    file << "scenario,variant,n,ns_per_op,bytes_per_object,allocations_per_op\n";
    for (const Row& row : rows) {
        file << row.scenario << ',' << row.variant << ',' << row.n << ',' << row.nsPerOperation
             << ',' << row.bytesPerObject << ',' << row.allocationsPerOperation << '\n';
    }
    file.close(); // Ошибки финальной записи должны попасть в обработчик main.
}

} // namespace

int main(int argc, char* argv[]) try {
    const bool quick = argc == 2 && std::string(argv[1]) == "--quick";
    if (argc != 1 && !quick) {
        std::cerr << "Usage: benchmark_runner [--quick]\n";
        return 1;
    }
    const std::vector<long long> sizes = quick ? std::vector<long long>{10, 1'000}
        : std::vector<long long>{10, 100, 1'000, 5'000, 100'000, 1'000'000, 10'000'000, 100'000'000};
    const auto measure = [quick](const char* scenario, const char* variant, long long n, auto run) {
        return Measure(scenario, variant, n, run, quick ? 2'000 : kMinOperations);
    };

    // 10^8 объектов потребуют около 10 ГБ оперативной памяти.
    constexpr long long kHoldLimit = 10'000'000;

    std::vector<Row> rows;
    PrintHeader();
    for (long long n : sizes) {
        rows.push_back(measure("create", "raw", n, CreateRaw));
        rows.push_back(measure("create", "UnqPtr", n, Create<UnqPtr<int>>));
        rows.push_back(measure("create", "ShrdPtr", n, Create<ShrdPtr<int>>));
        rows.push_back(measure("create", "unique_ptr", n, Create<std::unique_ptr<int>>));
        rows.push_back(measure("create", "shared_ptr", n, Create<std::shared_ptr<int>>));

        rows.push_back(measure("copy", "raw", n, CopyRaw));
        rows.push_back(measure("copy", "ShrdPtr", n, Copy<ShrdPtr<int>>));
        rows.push_back(measure("copy", "shared_ptr", n, Copy<std::shared_ptr<int>>));
    }

    // Отдельным проходом и последним: массовое освобождение памяти может менять
    // состояние кучи и искажать следующие за ним замеры create.
    for (long long n : sizes) {
        if (n > kHoldLimit) continue;
        rows.push_back(measure("hold", "raw", n, HoldRaw));
        rows.push_back(measure("hold", "UnqPtr", n, Hold<UnqPtr<int>>));
        rows.push_back(measure("hold", "ShrdPtr", n, Hold<ShrdPtr<int>>));
        rows.push_back(measure("hold", "unique_ptr", n, Hold<std::unique_ptr<int>>));
        rows.push_back(measure("hold", "shared_ptr", n, Hold<std::shared_ptr<int>>));
    }

    const char* output = quick ? "results/benchmark_quick.csv" : "results/benchmark.csv";
    WriteCsv(rows, output);
    std::cout << "\nCSV: " << output << '\n';
} catch (const std::exception& error) {
    std::cerr << "Benchmark failed: " << error.what() << '\n';
    return 1;
}
