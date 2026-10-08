#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>

namespace cpa
{
// Ordered binary save archive, following Cry's single serialization path.
// Names/groups describe the schema but add no bytes. Schema versioning and
// atomic file publication belong to the save owner, not to the archive.
class Serializer final
{
public:
    static Serializer CreateReader(const void* data, std::size_t size)
    {
        return Serializer(static_cast<const std::uint8_t*>(data), nullptr, size, true);
    }

    static Serializer CreateWriter(void* data, std::size_t size)
    {
        return Serializer(nullptr, static_cast<std::uint8_t*>(data), size, false);
    }

    bool IsReading() const
    {
        return m_reading;
    }

    bool IsWriting() const
    {
        return !m_reading;
    }

    bool IsOk() const
    {
        return m_ok;
    }

    bool IsComplete() const
    {
        return m_ok && m_position == m_size && m_depth == 0;
    }

    std::size_t GetPosition() const
    {
        return m_position;
    }

    const char* GetFailedField() const
    {
        return m_failedField;
    }

    void BeginGroup(const char*)
    {
        ++m_depth;
    }

    void EndGroup()
    {
        if (!m_depth)
        {
            Fail("EndGroup");
        }
        else
        {
            --m_depth;
        }
    }

    // Presence is explicit in binary optional groups; ordinary groups have no
    // encoding. On read the stored flag decides whether the group is entered.
    bool BeginOptionalGroup(const char* name, bool present)
    {
        Value(name, present);
        if (!IsOk() || !present)
        {
            return false;
        }
        BeginGroup(name);
        return true;
    }

    // Strings carry a uint32 byte length; reads are bounded before allocation.
    void Value(const char* name, std::string& value)
    {
        if (!m_ok)
        {
            return;
        }
        constexpr std::size_t maximumStringBytes = 1024u * 1024u;
        if (IsWriting() && value.size() > maximumStringBytes)
        {
            Fail(name);
            return;
        }
        std::uint32_t length = IsWriting() ? static_cast<std::uint32_t>(value.size()) : 0u;
        Value(name, length);
        if (!IsOk())
        {
            return;
        }
        if (length > maximumStringBytes || length > m_size - m_position)
        {
            Fail(name);
            return;
        }
        if (length)
        {
            if (IsReading())
            {
                std::string decoded(reinterpret_cast<const char*>(m_input + m_position), length);
                value.swap(decoded);
            }
            else
            {
                std::memcpy(m_output + m_position, value.data(), length);
            }
        }
        else if (IsReading())
        {
            value.clear();
        }
        m_position += length;
    }

    template <class T>
    void Value(const char* name, T& value)
    {
        static_assert(!std::is_pointer_v<T>, "Serialize identities, never native pointers");
        if (!m_ok)
        {
            return;
        }
        if constexpr (std::is_enum_v<T>)
        {
            auto raw = static_cast<std::underlying_type_t<T>>(value);
            Value(name, raw);
            if (IsReading() && IsOk())
            {
                value = static_cast<T>(raw);
            }
        }
        else if constexpr (std::is_same_v<T, bool>)
        {
            std::uint8_t raw = value ? 1u : 0u;
            Value(name, raw);
            if (IsReading() && IsOk())
            {
                if (raw > 1u)
                {
                    Fail(name);
                }
                else
                {
                    value = raw != 0u;
                }
            }
        }
        else if constexpr (std::is_integral_v<T> || std::is_floating_point_v<T>)
        {
            static_assert(sizeof(T) <= sizeof(std::uint64_t));
            if (sizeof(T) > m_size - m_position)
            {
                Fail(name);
                return;
            }
            std::uint64_t bits = 0;
            if (IsWriting())
            {
                if constexpr (std::is_integral_v<T>)
                {
                    bits = static_cast<std::make_unsigned_t<T>>(value);
                }
                else
                {
                    static_assert(std::numeric_limits<T>::is_iec559 && (sizeof(T) == 4 || sizeof(T) == 8));
                    using Bits = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
                    Bits raw{};
                    std::memcpy(&raw, &value, sizeof(T));
                    bits = raw;
                }
                for (std::size_t i = 0; i < sizeof(T); ++i)
                {
                    m_output[m_position + i] = static_cast<std::uint8_t>(bits >> (8u * i));
                }
            }
            else
            {
                for (std::size_t i = 0; i < sizeof(T); ++i)
                {
                    bits |= static_cast<std::uint64_t>(m_input[m_position + i]) << (8u * i);
                }
                if constexpr (std::is_integral_v<T>)
                {
                    const auto raw = static_cast<std::make_unsigned_t<T>>(bits);
                    std::memcpy(&value, &raw, sizeof(T));
                }
                else
                {
                    using Bits = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
                    const auto raw = static_cast<Bits>(bits);
                    std::memcpy(&value, &raw, sizeof(T));
                }
            }
            m_position += sizeof(T);
        }
        else
        {
            BeginGroup(name);
            value.Serialize(*this);
            EndGroup();
        }
    }

    template <class T, std::size_t N>
    void Value(const char* name, T (&values)[N])
    {
        BeginGroup(name);
        for (auto& value : values)
        {
            Value(name, value);
        }
        EndGroup();
    }

    template <class T, std::size_t N>
    void Value(const char* name, std::array<T, N>& values)
    {
        BeginGroup(name);
        for (auto& value : values)
        {
            Value(name, value);
        }
        EndGroup();
    }

private:
    Serializer(const std::uint8_t* input, std::uint8_t* output, std::size_t size, bool reading) :
        m_input(input),
        m_output(output),
        m_size(size),
        m_reading(reading)
    {
        if (size && !(reading ? input : output))
        {
            Fail("buffer");
        }
    }

    void Fail(const char* field)
    {
        if (m_ok)
        {
            m_failedField = field;
        }
        m_ok = false;
    }

    const std::uint8_t* m_input;
    std::uint8_t* m_output;
    std::size_t m_size;
    std::size_t m_position = 0;
    std::size_t m_depth = 0;
    bool m_reading;
    bool m_ok = true;
    const char* m_failedField = nullptr;
};
} // namespace cpa
