#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <ostream>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

template <class T>
class dynamic_array {
public:
    dynamic_array() = default;

    ~dynamic_array() {
        delete[] array;
    }

    dynamic_array(const dynamic_array&) = delete;
    dynamic_array& operator=(const dynamic_array&) = delete;

    dynamic_array(dynamic_array&& other) noexcept
        : array(std::exchange(other.array, nullptr))
        , curr_size(std::exchange(other.curr_size, 0))
        , max_size(std::exchange(other.max_size, 0)) {}

    dynamic_array& operator=(dynamic_array&& other) noexcept {
        if (this != &other) {
            delete[] array;
            array = std::exchange(other.array, nullptr);
            curr_size = std::exchange(other.curr_size, 0);
            max_size = std::exchange(other.max_size, 0);
        }
        return *this;
    }

    void reallocate(std::size_t new_capacity) {
        assert(curr_size <= new_capacity && "Zbyt mala pojemnosc docelowa!");

        T* new_array = new T[new_capacity];
        for (auto i : std::views::iota(0uz, curr_size)) {
            new_array[i] = std::move(array[i]);
        }

        delete[] array;
        array = new_array;
        max_size = new_capacity;
    }

    void reserve(std::size_t new_capacity) {
        if (new_capacity > max_size) {
            reallocate(new_capacity);
        }
    }

    void push_back(const T& data) {
        ensure_capacity_for_one();
        array[curr_size++] = data;
    }

    void push_back(T&& data) {
        ensure_capacity_for_one();
        array[curr_size++] = std::move(data);
    }

    template <typename... Args>
    T& emplace_back(Args&&... args) {
        ensure_capacity_for_one();
        array[curr_size] = T(std::forward<Args>(args)...);
        return array[curr_size++];
    }

    void pop_back() {
        if (curr_size == 0) return;
        --curr_size;

        if (curr_size < max_size / 4 && max_size > MIN_CAPACITY) {
            reallocate(std::max(MIN_CAPACITY, max_size / 2));
        }
    }

    [[nodiscard]] T& back() {
        if (curr_size == 0) throw std::out_of_range("Tablica jest pusta");
        return array[curr_size - 1];
    }

    [[nodiscard]] const T& back() const {
        if (curr_size == 0) throw std::out_of_range("Tablica jest pusta");
        return array[curr_size - 1];
    }

    [[nodiscard]] T get(std::size_t index) const { return (*this)[index]; }
    void set(std::size_t index, T data) { (*this)[index] = std::move(data); }

    void clear() {
        delete[] array;
        array = new T[1];
        curr_size = 0;
        max_size = 1;
    }

    [[nodiscard]] std::string to_string(std::size_t l = 8) const {
        std::ostringstream ss;
        ss << "Rozmiar: " << curr_size << "/" << max_size
            << (curr_size > 0 ? " | Elementy: " : " | Brak Elementów");

        const auto limit = std::min(curr_size, l);
        for (auto i : std::views::iota(0uz, limit)) {
            if constexpr (std::is_pointer_v<T>) {
                if (array[i] != nullptr) ss << *array[i] << " ";
                else ss << "NULL ";
            }
            else {
                ss << array[i] << " ";
            }
        }
        if (curr_size > l) ss << "...";
        return ss.str();
    }

    [[nodiscard]] bool empty() const noexcept { return curr_size == 0; }
    [[nodiscard]] std::size_t size() const noexcept { return curr_size; }
    [[nodiscard]] std::size_t capacity() const noexcept { return max_size; }
    [[nodiscard]] std::size_t get_curr_size() const noexcept { return curr_size; }
    [[nodiscard]] std::size_t get_max_size() const noexcept { return max_size; }

    [[nodiscard]] T* data() noexcept { return array; }
    [[nodiscard]] const T* data() const noexcept { return array; }

    [[nodiscard]] T* begin() noexcept { return array; }
    [[nodiscard]] T* end() noexcept { return array + curr_size; }
    [[nodiscard]] const T* begin() const noexcept { return array; }
    [[nodiscard]] const T* end() const noexcept { return array + curr_size; }

    T& operator[](std::size_t index) {
        if (index >= curr_size)
            throw std::out_of_range("Indeks poza zakresem");
        return array[index];
    }

    const T& operator[](std::size_t index) const {
        if (index >= curr_size)
            throw std::out_of_range("Indeks poza zakresem");
        return array[index];
    }

private:
    static constexpr std::size_t MIN_CAPACITY = 16;

    T* array = new T[1];
    std::size_t curr_size = 0;
    std::size_t max_size = 1;

    void ensure_capacity_for_one() {
        if (curr_size >= max_size) {
            auto new_max = (max_size * 3 + 1) / 2;
            if (new_max <= curr_size) new_max = curr_size + 1;
            reallocate(new_max);
        }
    }
};