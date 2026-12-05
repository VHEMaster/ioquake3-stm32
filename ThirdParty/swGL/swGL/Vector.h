#pragma once

#include <type_traits>
#include <limits>
#include "OpenGL.h"
#include "Defines.h"

namespace SWGL {

    //
    //
    //
    class Vector {

    public:
        Vector(float x, float y, float z, float w);
        Vector() = default;
        ~Vector() = default;

    public:
#ifdef SWGL_SYNC_DRAW
        float &x() { return m_data[3]; }
        float &y() { return m_data[2]; }
        float &z() { return m_data[1]; }
        float &w() { return m_data[0]; }
        const float &x() const { return m_data[3]; }
        const float &y() const { return m_data[2]; }
        const float &z() const { return m_data[1]; }
        const float &w() const { return m_data[0]; }

        float &r() { return m_data[3]; }
        float &g() { return m_data[2]; }
        float &b() { return m_data[1]; }
        float &a() { return m_data[0]; }
        const float &r() const { return m_data[3]; }
        const float &g() const { return m_data[2]; }
        const float &b() const { return m_data[1]; }
        const float &a() const { return m_data[0]; }
#else
        float &x();
        float &y();
        float &z();
        float &w();
        const float &x() const;
        const float &y() const;
        const float &z() const;
        const float &w() const;

        float &r();
        float &g();
        float &b();
        float &a();
        const float &r() const;
        const float &g() const;
        const float &b() const;
        const float &a() const;
#endif

    public:
        float &operator[](int idx);
        const float &operator[](int idx) const;

    public:
        Vector &operator*=(const float &rhs);
        friend Vector operator*(const Vector &lhs, const float &rhs);
        friend Vector operator-(const Vector &lhs, const Vector &rhs);
        friend Vector operator+(const Vector &lhs, const Vector &rhs);

    public:
        static Vector lerp(const Vector &vA, const Vector &vB, const float t);
        
        static float dot(const Vector &vA, const Vector &vB);
        static float length(const Vector &v);
        static Vector normalize(const Vector &v);
        
        static float dot3(const Vector &vA, const Vector &vB);
        static float length3(const Vector &v);
        static Vector normalize3(const Vector &v);

    public:
        template<typename T>
        static INLINED std::enable_if_t<std::is_integral<T>::value && std::is_signed<T>::value, float> normalizeInteger(T value) {

            static constexpr auto max = static_cast<float>(std::numeric_limits<T>::max());
            static constexpr auto min = static_cast<float>(std::numeric_limits<T>::min());

            return (static_cast<float>(value) * 2.0f + 1.0f) / (max - min);
        }

        template<typename T>
        static INLINED std::enable_if_t<std::is_integral<T>::value && std::is_unsigned<T>::value, float> normalizeInteger(T value) {

            static constexpr auto max = static_cast<float>(std::numeric_limits<T>::max());

            return static_cast<float>(value) / max;
        }

    private:
        float m_data[4];
    };
}
