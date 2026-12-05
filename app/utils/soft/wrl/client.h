#pragma once
// ComPtr mínimo (mismo interfaz que Microsoft::WRL::ComPtr) para los objetos de la capa D3D11 por software.
#include <memory>
#include <utility>

namespace Microsoft { namespace WRL {
    template <typename T> class ComPtr {
        public:
        ComPtr() = default;
        ComPtr(std::nullptr_t) {}
        ComPtr(T* p) : m_ptr(p) { if (m_ptr) m_ptr->AddRef(); }
        ComPtr(const ComPtr& o) : m_ptr(o.m_ptr) { if (m_ptr) m_ptr->AddRef(); }
        ComPtr(ComPtr&& o) noexcept : m_ptr(o.m_ptr) { o.m_ptr = nullptr; }
        template <typename U> ComPtr(const ComPtr<U>& o) : m_ptr(o.Get()) { if (m_ptr) m_ptr->AddRef(); }
        ~ComPtr() { if (m_ptr) m_ptr->Release(); }

        ComPtr& operator=(const ComPtr& o) { if (this != std::addressof(o)) { ComPtr tmp(o); Swap(tmp); } return *this; }
        ComPtr& operator=(ComPtr&& o) noexcept { if (this != std::addressof(o)) { Reset(); m_ptr = o.m_ptr; o.m_ptr = nullptr; } return *this; }
        ComPtr& operator=(T* p) { ComPtr tmp(p); Swap(tmp); return *this; }

        T* Get() const { return m_ptr; }
        T* operator->() const { return m_ptr; }
        T& operator*() const { return *m_ptr; }
        T** GetAddressOf() { return &m_ptr; }
        T** ReleaseAndGetAddressOf() { Reset(); return &m_ptr; }
        T** operator&() { return ReleaseAndGetAddressOf(); }
        explicit operator bool() const { return m_ptr != nullptr; }
        void Reset() { if (m_ptr) { m_ptr->Release(); m_ptr = nullptr; } }
        T* Detach() { T* p = m_ptr; m_ptr = nullptr; return p; }
        void Attach(T* p) { Reset(); m_ptr = p; }
        void Swap(ComPtr& o) { std::swap(m_ptr, o.m_ptr); }
        bool operator==(const ComPtr& o) const { return m_ptr == o.m_ptr; }
        bool operator!=(const ComPtr& o) const { return m_ptr != o.m_ptr; }
        bool operator==(std::nullptr_t) const { return m_ptr == nullptr; }
        bool operator!=(std::nullptr_t) const { return m_ptr != nullptr; }

        private:
        T* m_ptr = nullptr;
    };
} }
