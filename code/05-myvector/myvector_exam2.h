#include <cstdio>
#include <utility>

template <typename T>
class MyVector {
    public:
        MyVector();
        ~MyVector();
        void push_back(const T& v);
        void reserve(size_t n);
        size_t size();
        size_t capacity();
        MyVector(const MyVector& other);
        MyVector& operator=(const MyVector& other);
        T& operator[](size_t i);
    private:
        T* data_;
        size_t size_;
        size_t capacity_;
};

template <typename T> 
MyVector<T>::MyVector() {
    data_ = nullptr;
    size_ = 0;
    capacity_ = 0;
}

template <typename T> 
MyVector<T>::~MyVector() {
    delete[] data_;
    size_ = 0;
    capacity_ = 0;
}

template <typename T> 
size_t MyVector<T>::size() {
    return size_;
}

template <typename T> 
size_t MyVector<T>::capacity() {
    return capacity_;
}

template <typename T> 
void MyVector<T>::push_back(const T& v) {
    if (size_ + 1 > capacity_) {
        reserve(capacity_ == 0 ? 1 : 2 * capacity_);
    }
    data_[size_] = v;
    size_ = size_ + 1;
}

template <typename T>
void MyVector<T>::reserve(size_t n) {
    if (capacity_ >= n)  return;
    T* data = new T[n];
    for (size_t i = 0;i < size_;i++) {
        data[i] = std::move(data_[i]);
    }
    delete[] data_;
    data_ = data;
    capacity_ = n;
}

template <typename T>
MyVector<T>::MyVector(const MyVector& other) {
    data_ = new T[other.capacity_];
    for (size_t i = 0;i < other.size_;i++) {
        data_[i] = other.data_[i];
    }
    size_ = other.size_;
    capacity_ = other.capacity_;
}

template <typename T>
MyVector<T>& MyVector<T>::operator=(const MyVector& other) {
    if (this == &other) return *this;
    delete[] data_;
    data_ = new T[other.capacity_];
    for (size_t i = 0;i < other.size_;i++) {
        data_[i] = other.data_[i];
    }
    size_ = other.size_;
    capacity_ = other.capacity_;
    return *this;
}

template <typename T>
T& MyVector<T>::operator[](size_t i) {
    return data_[i];
}