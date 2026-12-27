#include <algorithm>
#include <array>
#include <cassert>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
    #include <Windows.h>
    #undef min
    #undef max
    const std::string_view PROGRAM_FILE = "GenieTool.exe";
#else
    #include <byteswap.h>
    #define _byteswap_ushort __bswap_16
    const std::string_view PROGRAM_FILE = "GenieTool";
#endif

#include "json.hpp"

using uchar = unsigned char;
using revision_t = char;
using region_t = char;

const std::string_view PROGRAM_VERSION = "1.0";

const unsigned TEXTUAL_CODE_LEN = 8;
const unsigned CODE_CHAR_BIT_LEN = 5;
const revision_t DEFAULT_REV = '\0';
const unsigned CODE_CONTEXT_MARGIN = 1;
const unsigned CODE_CONTEXT_NUM_WORDS = CODE_CONTEXT_MARGIN * 2 + 1;

const std::string_view WARNING_COLOR = "\033[33m";
const std::string_view ERROR_COLOR = "\033[31m";
const std::string_view NOTICE_COLOR = "\033[32m";
const std::string_view RESET_COLOR = "\033[0m";

const size_t MAX_MUTEX_CODES = 7;
const size_t MAX_CODE_SETS = 15;
const size_t MAX_REVISIONS = 4;
const size_t MAX_CHEAT_CODES = 5;
const size_t MAX_CHECKSUM_COLLISIONS = 7;
const size_t MAX_DESCRIPTION_LEN = 106;

const std::filesystem::path INC_SUBDIR = "inc";
const std::filesystem::path SRC_SUBDIR = "src";
const std::filesystem::path RES_SUBDIR = "res";

const int SUCCESS = 0;
const int ERR_INVALID_ARGS = 1;
const int ERR_NO_FILES_FOUND = 2;
const int ERR_FILE_EMPTY = 3;
const int ERR_EXCEPTION = 4;

static bool gbUseColors = true;

struct PathHash
{
    auto operator()(const std::filesystem::path &p) const noexcept
    {
        return std::filesystem::hash_value(p);
    }
};

using PathSet = std::unordered_set<std::filesystem::path, PathHash>;

class json_parse_error : public std::runtime_error
{
    public:
        json_parse_error(std::string_view path, std::string_view error) :
            std::runtime_error(std::format("{}: {}", path, error))
        {
        }
        json_parse_error(std::string_view path, std::string_view member, std::string_view error) :
            std::runtime_error(std::format("{}.{}: {}", path, member, error))
        {
        }
};

class TextualCode;
void fromJson(const nlohmann::json &j, std::string_view path, std::map<revision_t, PathSet> &o,
              const std::set<revision_t> &revisions);
void fromJson(const nlohmann::json &j, std::string_view path, std::map<revision_t, TextualCode> &o,
              const std::set<revision_t> &revisions);

template<typename T>
void fromJson(const nlohmann::json &j, std::string_view path, T &result)
{
    try
    {
        j.get_to(result);
    }
    catch (const nlohmann::detail::type_error &e)
    {
        throw json_parse_error(path, std::format("invalid value type: {}", e.what()));
    }
}

template<>
void fromJson<uint16_t>(const nlohmann::json &j, std::string_view path, uint16_t &result)
{
    uint64_t value;
    fromJson<uint64_t>(j, path, value);
    if (value > std::numeric_limits<uint16_t>::max())
    {
        throw json_parse_error(path, std::format("{} is more than max possible word value ({})", value,
                               std::numeric_limits<uint16_t>::max()));
    }
    result = uint16_t(value);
}

template<typename T>
nlohmann::json toJsonArray(const T &array)
{
    auto j = nlohmann::json::array();
    for (const auto &item : array)
    {
        auto jElement = nlohmann::json();
        to_json(jElement, item);
        j.push_back(jElement);
    }
    return j;
}

template<typename T>
void fromJsonArray(const nlohmann::json &j, std::string_view path, T &array)
{
    array.clear();
    size_t index = 0;
    if (!j.is_array())
        throw json_parse_error(path, "is not an array");
    for (const auto &jElement : j)
    {
        typename T::value_type item;
        fromJson(jElement, std::format("{}[{}]", path, index), item);
        array.emplace_back(std::move(item));
        index++;
    }
}

template<typename T>
void fromJsonSet(const nlohmann::json &j, std::string_view path, T &set)
{
    set.clear();
    size_t index = 0;
    if (!j.is_array())
        throw json_parse_error(path, "is not an array");
    for (const auto &jElement : j)
    {
        std::string itemPath = std::format("{}[{}]", path, index);
        typename T::value_type item;
        fromJson(jElement, itemPath, item);
        if (!set.insert(item).second)
            throw json_parse_error(itemPath, "duplicate item");
        index++;
    }
}

template<typename T, typename... Ts>
void fromJsonObj(const nlohmann::json &j, std::string_view objName, std::string_view memberName, T &result,
                 Ts &&... params)
{
    std::string name = objName.empty() ? std::string(memberName) : std::format("{}.{}", objName, memberName);

    try
    {
        fromJson(j.at(memberName), name, result, std::forward<Ts>(params)...);
    }
    catch (const nlohmann::detail::exception &e)
    {
        if (j.is_null() || e.id == 403 /* out_of_range.403 */)
            throw json_parse_error(objName, std::format("member \"{}\" not found : {}", name, e.what()));
        throw json_parse_error((objName.empty() ? "{}" : objName), std::format("invalid value type: {}", e.what()));
    }
}

template<typename T>
bool fromJsonObjOpt(const nlohmann::json &objectValue, std::string_view objectName, std::string_view memberName,
                    T &result)
{
    if (objectValue.find(memberName) == objectValue.end())
        return false;

    T value;
    fromJsonObj(objectValue, objectName, memberName, value);
    result = std::move(value);
    return true;
}

template<typename T>
std::optional<T> fromJsonObjOpt(const nlohmann::json &objectValue, std::string_view objectName,
                                std::string_view memberName)
{
    if (objectValue.find(memberName) == objectValue.end())
        return std::nullopt;

    T value;
    fromJsonObj(objectValue, objectName, memberName, value);
    return value;
}

class RomFileError : public std::runtime_error
{
    public:
        explicit RomFileError(std::string_view filename, std::string_view text) :
            std::runtime_error(std::format("\"{}\": {}", filename, text))
        {
        }
};

class FileOpenError : public std::runtime_error
{
    public:
        explicit FileOpenError(const std::filesystem::path &path) :
            std::runtime_error(std::format("Failed to open file \"{}\"", path.string()))
        {
        }
};

class FileEofError : public std::runtime_error
{
    public:
        explicit FileEofError(const std::filesystem::path &path) :
            std::runtime_error(std::format("Unexpected end-of-file while reading file \"{}\"", path.string()))
        {
        }
};

class FileReadError : public std::runtime_error
{
    public:
        explicit FileReadError(const std::filesystem::path &path) :
            std::runtime_error(std::format("Error while reading from file \"{}\"", path.string()))
        {
        }
};

class FileWriteError : public std::runtime_error
{
    public:
        explicit FileWriteError(const std::filesystem::path &path) :
            std::runtime_error(std::format("Error while writing to file \"{}\"", path.string()))
        {
        }
};

class FileCreateError : public std::runtime_error
{
    public:
        explicit FileCreateError(const std::filesystem::path &path) :
            std::runtime_error(std::format("Failed to create file \"{}\"", path.string()))
        {
        }
};

void printError(std::string_view sText)
{
    if (gbUseColors)
        std::cout << ERROR_COLOR << "ERROR: " << sText << RESET_COLOR << std::endl;
    else
        std::cout << "ERROR: " << sText << std::endl;
}

void printWarning(std::string_view sText)
{
    if (gbUseColors)
        std::cout << WARNING_COLOR << "WARNING: " << sText << RESET_COLOR << std::endl;
    else
        std::cout << "WARNING: " << sText << std::endl;
}

void printNotice(std::string_view sText)
{
    if (gbUseColors)
        std::cout << NOTICE_COLOR << sText << RESET_COLOR << std::endl;
    else
        std::cout << sText << std::endl;
}

class CRC16
{
    public:
        CRC16() = default;
        explicit CRC16(std::span<const uint8_t> buffer);

        uint16_t addChunk(std::span<const uint8_t> buffer);
        uint16_t addByte(uint8_t value);

        uint16_t result() const
        {
            return m_crc;
        }

        void reset()
        {
            m_crc = 0;
        }

    private:
        uint16_t m_crc{ 0 };

        struct Vector : public std::array<uint16_t, 256>
        {
            public:
                Vector()
                {
                    for (size_t i = 0; i < size(); i++)
                    {
                        auto value = uint16_t(i);
                        for (int bit = 0; bit < 8; bit++)
                        {
                            if (value & 1)
                                value = (value >> 1) ^ 0xA001;
                            else
                                value >>= 1;
                        }
                        at(i) = value;
                    }
                }
        };
        static Vector m_vector;
};

CRC16::Vector CRC16::m_vector;

CRC16::CRC16(std::span<const uint8_t> buffer)
{
    addChunk(buffer);
}

uint16_t CRC16::addByte(uint8_t value)
{
    m_crc = (m_crc >> 8) ^ m_vector[(m_crc ^ value) & 0xFF];
    return result();
}

uint16_t CRC16::addChunk(std::span<const uint8_t> buffer)
{
    for (auto item : buffer)
        addByte(item);
    return result();
}

struct Range
{
    Range() = default;
    Range(size_t from, size_t to)
    {
        if (to < from)
            throw std::range_error(std::format("Invalid range: to({}) < from({})", to, from));
    }

    std::string toString() const
    {
        return std::format("{}-{}", from, to);
    }

    void offset(int delta)
    {
        from += delta;
        to += delta;
    }

    size_t from{ 0 };
    size_t to{ 0 };
};

template<>
void fromJson(const nlohmann::json &j, std::string_view path, Range &o)
{
    fromJsonObj(j, path, "from", o.from);
    fromJsonObj(j, path, "to", o.to);
}

template<>
void fromJson(const nlohmann::json &j, std::string_view path, std::vector<Range> &o)
{
    fromJsonArray(j, path, o);
}

struct DisjointRanges
{
    DisjointRanges() = default;
    explicit DisjointRanges(const std::vector<Range> &ranges)
    {
        if (ranges.size() != 2)
            throw std::range_error("Only 2 disjoint ranges are supported");
        first = ranges[0];
        second = ranges[1];
        validate();
    }
    DisjointRanges(const Range &r1, const Range &r2) : first(r1), second(r2)
    {
        validate();
    }

    void validate() const
    {
        if ((first.to >= second.from && first.from <= second.from) ||
            (second.to >= first.from && second.from <= first.from))
        {
            throw std::range_error(
                std::format("Disjoint ranges partially overlap: {}:{}", first.toString(), second.toString()));
        }
    }

    std::string toString() const
    {
        return std::format("{}:{}", first.toString(), second.toString());
    }

    void offset(int delta)
    {
        first.offset(delta);
        second.offset(delta);
    }

    Range first;
    Range second;
};

template<>
void fromJson(const nlohmann::json &j, std::string_view path, DisjointRanges &o)
{
    std::vector<Range> ranges;
    fromJsonObj(j, path, "ranges", ranges);
    o = DisjointRanges(ranges);
}

std::string makePrintable(char ch)
{
    if (std::isgraph(uchar(ch)))
    {
        std::string res(3, '\'');
        res[1] = ch;
        return res;
    }
    return std::format("\\x{:02X}", unsigned(ch));
}

std::string toString(const std::set<char> &chars)
{
    std::string result;

    for (auto ch : chars)
    {
        if (ch == DEFAULT_REV)
            continue;
        result += makePrintable(ch) + ',';
    }

    if (!result.empty())
        result.resize(result.length() - 1);
    return result;
}

template<class T>
bool fromString(std::string_view sv, T &value, int base = 10)
{
    T prevValue = value;

    const auto ptrEnd = sv.data() + sv.size();
    const auto res = std::from_chars(sv.data(), ptrEnd, value, base);
    if (res.ec == std::errc{ } && (res.ptr == ptrEnd || *(res.ptr) == '\0'))
        return true;

    value = prevValue;
    return false;
}

struct BinaryCode
{
    BinaryCode() = default;
    BinaryCode(uint32_t addr, uint16_t val) : address(addr), value(val)
    {
    }
    explicit BinaryCode(const TextualCode &code);
    explicit BinaryCode(std::string_view svText);

    static constexpr uint8_t encodeChar(char ch)
    {
        if (ch >= '0' && ch <= '9')
            return ch - '0' + 0x16;
        if (ch >= 'A' && ch <= 'H')
            return ch - 'A';
        if (ch >= 'J' && ch <= 'N')
            return ch - 'A' - 1;
        if (ch == 'P')
            return ch - 'A' - 2;
        if (ch >= 'R' && ch <= 'T')
            return ch - 'A' - 3;
        return ch - 'A' - 4;
    }
    void transform();
    BinaryCode reverseTransform() const;

    static uint16_t rol16(uint16_t value, uint16_t number)
    {
        return uint16_t((value << number) | (value >> (16 - number)));
    }

    static uint8_t ror8(uint8_t value, uint16_t number)
    {
        return uint8_t((value >> number) | (value << (8 - number)));
    }

    static uint8_t rol8(uint8_t value, uint16_t number)
    {
        return uint8_t((value << number) | (value >> (8 - number)));
    }

    std::string toString() const;

    uint32_t address{ 0 };
    uint16_t value{ 0 };
};

class TextualCode
{
    public:
        explicit TextualCode(const BinaryCode &code);
        explicit TextualCode(std::string_view svText);

        std::string toString() const;

        static constexpr bool isValidChar(char ch)
        {
            if (ch >= '0' && ch <= '9')
                return true;
            if (ch < 'A' || ch > 'Z')
                return false;
            if (ch == 'I' || ch == 'O' || ch == 'Q' || ch == 'U')
                return false;
            return true;
        }

        char operator[](size_t i) const
        {
            return m_code[i];
        }

    private:
        static constexpr char decodeChar(uint8_t value)
        {
            if (value >= BinaryCode::encodeChar('0') && value <= BinaryCode::encodeChar('9'))
                return value - 0x16 + '0';
            if (value <= BinaryCode::encodeChar('H'))
                return value + 'A';
            if (value >= BinaryCode::encodeChar('J') && value <= BinaryCode::encodeChar('N'))
                return value + 'A' + 1;
            if (value == BinaryCode::encodeChar('P'))
                return value + 'A' + 2;
            if (value >= BinaryCode::encodeChar('R') && value <= BinaryCode::encodeChar('T'))
                return value + 'A' + 3;
            return value + 'A' + 4;
        }

        std::array<char, TEXTUAL_CODE_LEN> m_code;
};

BinaryCode::BinaryCode(std::string_view svText)
{
    static const std::regex pattern("^\\s*([0-9A-Fa-f]{1,6})\\s*:\\s*([0-9A-Fa-f]{1,4})\\s*$");

    std::match_results<std::string_view::const_iterator> matches;
    if (!std::regex_search(svText.begin(), svText.end(), matches, pattern))
        throw std::invalid_argument(std::format("Binary code '{}' is not in valid format 'ADDRESS:VALUE'", svText));
    else
    {
        assert(matches.size() == 3);
        std::string_view svAddress(&matches[1].first[0], size_t(matches[1].length()));
        if (!fromString(svAddress, address, 16))
            throw std::invalid_argument(std::format("Failed to convert \"{}\" to address", svAddress));
        std::string_view svValue(&matches[2].first[0], size_t(matches[2].length()));
        if (!fromString(svValue, value, 16))
            throw std::invalid_argument(std::format("Failed to convert \"{}\" to value", svValue));
    }
}

BinaryCode::BinaryCode(const TextualCode &code)
{
    for (unsigned i = 0; i < TEXTUAL_CODE_LEN; i++)
    {
        for (unsigned bit = 0; bit < CODE_CHAR_BIT_LEN; bit++)
        {
            address <<= 1;
            address |= ((value & 0x8000) ? 1 : 0);
            value <<= 1;
        }
        value |= encodeChar(code[i]);
    }
    transform();
}

void BinaryCode::transform()
{
    auto lo_byte = uint8_t(value);
    value = rol16(value, 8);
    value = (value & 0xFF00) | ror8(uint8_t(value), 3);
    value = rol16(value, 8);
    uint32_t tmp = (address >> 16) | (address << 16);
    value = (value & 0xFF00) | (tmp & 0xFF);
    address = (address & 0xFFFF00) | lo_byte;
    address = (address & 0x00FFFF) | (tmp & 0xFF0000);
}

BinaryCode BinaryCode::reverseTransform() const
{
    BinaryCode result(*this);
    uint32_t tmp = result.address;
    result.address = (result.address & 0xFF0000) | result.value;
    result.address = (result.address >> 16) | (result.address << 16);
    result.address = (result.address & 0xFF0000) | (tmp & 0xFFFF);
    auto lo_byte = uint8_t(tmp);
    tmp = (tmp >> 16) | (tmp << 16);
    result.address = (result.address & 0xFFFF00) | (tmp & 0xFF);
    result.value = rol16(result.value, 8);
    result.value = (result.value & 0xFF00) | rol8(result.value & 0xFF, 3);
    result.value = rol16(result.value, 8);
    result.value = (result.value & 0xFF00) | lo_byte;
    return result;
}

std::string BinaryCode::toString() const
{
    return std::format("{:06X}:{:04X}", address, value);
}

TextualCode::TextualCode(std::string_view svText)
{
    static const std::regex pattern("^\\s*([0-9A-HJ-NPR-TV-Z]{4})\\s*-\\s*([0-9A-HJ-NPR-TV-Z]{4})\\s*$");
    std::match_results<std::string_view::const_iterator> matches;
    if (!std::regex_search(svText.begin(), svText.end(), matches, pattern))
        throw std::invalid_argument(std::format("Invalid textual code '{}'", svText));
    else
    {
        assert(matches.size() == 3);
        assert(matches[1].length() == 4);
        std::ranges::copy_n(matches[1].first, 4, &m_code[0]);
        assert(matches[2].length() == 4);
        std::ranges::copy_n(matches[2].first, 4, &m_code[4]);
    }
}

TextualCode::TextualCode(const BinaryCode &code)
{
    auto binCode = code.reverseTransform();

    char *ptr = &m_code[TEXTUAL_CODE_LEN - 1];
    unsigned short value = binCode.value;
    for (int i = 0; i < 3; i++)
    {
        *ptr-- = decodeChar(value & 0x1F);
        value >>= 5;
    }

    unsigned long addr = binCode.address;
    value |= (unsigned short)addr << 1;
    *ptr-- = decodeChar(value & 0x1F);

    addr >>= 4;
    for (int i = 0; i < 4; i++)
    {
        *ptr-- = decodeChar(addr & 0x1F);
        addr >>= 5;
    }
}

std::string TextualCode::toString() const
{
    std::string sRes;
    sRes.reserve(TEXTUAL_CODE_LEN + 1);
    for (size_t i = 0; i < TEXTUAL_CODE_LEN; i++)
    {
        if (i > 0 && i % 4 == 0)
            sRes += '-';
        sRes += m_code[i];
    }
    return sRes;
}

struct Cheat
{
    Cheat() = default;
    Cheat(Cheat &&) noexcept = default;

    std::map<revision_t, std::vector<TextualCode>> codes;
    std::string description;
};

struct CodeContext
{
    using ValuesArray = std::array<uint16_t, CODE_CONTEXT_NUM_WORDS>;

    CodeContext()
    {
        values.fill(0);
    }
    CodeContext(CodeContext &&other) noexcept = default;
    CodeContext(const CodeContext &other) = default;

    uint32_t address{ 0 };
    ValuesArray values;

    bool operator==(const CodeContext &other) const
    {
        if (address != other.address)
            return false;

        for (size_t i = 0; i < values.size(); i++)
        {
            if (values[i] != other.values[i])
                return false;
        }
        return true;
    }
};

inline bool operator==(const std::vector<CodeContext> &v1, const std::vector<CodeContext> &v2)
{
    if (v1.empty() || v2.empty())
        return false;
    if (v1.size() != v2.size())
        return false;
    return std::ranges::all_of(v2, [&v1](const CodeContext& ctx) { return (std::ranges::find(v1, ctx) != v1.end()); });
}

void to_json(nlohmann::json &j, const CodeContext::ValuesArray &values)
{
    j = nlohmann::json::array();
    for (const auto item : values)
    {
        auto jElement = nlohmann::json(item);
        j.push_back(jElement);
    }
}

void to_json(nlohmann::json &j, const CodeContext &context)
{
    j = nlohmann::json();
    j["a"] = context.address;
    j["d"] = context.values;
}

void fromJson(const nlohmann::json &j, std::string_view path, CodeContext::ValuesArray &arrayValues)
{
    std::vector<uint16_t> values;
    fromJsonArray(j, path, values);
    if (values.size() != arrayValues.size())
    {
        throw json_parse_error(
            path, std::format("invalid number of elements ({}), expected {}", values.size(), arrayValues.size()));
    }

    std::ranges::copy(values, arrayValues.begin());
}

void fromJson(const nlohmann::json &j, std::string_view path, CodeContext &context)
{
    fromJsonObj(j, path, "a", context.address);
    fromJsonObj(j, path, "d", context.values);
}

class CachedRomContext
{
    public:
        CachedRomContext() = default;
        explicit CachedRomContext(const std::vector<CodeContext> &context) : m_context(context)
        {
        }
        explicit CachedRomContext(std::vector<CodeContext> &&context) noexcept : m_context(std::move(context))
        {
        }

        const std::vector<CodeContext> &context() const
        {
            return m_context;
        }

        void update(const std::vector<CodeContext> &other);
        std::optional<CodeContext> findByAddress(uint32_t address) const;

    private:
        std::vector<CodeContext> m_context;
};

void CachedRomContext::update(const std::vector<CodeContext> &other)
{
    for (auto &context : other)
    {
        auto it = std::ranges::find(m_context, context);
        if (it == m_context.end())
            m_context.push_back(context);
    }
}

std::optional<CodeContext> CachedRomContext::findByAddress(uint32_t address) const
{
    auto it =
    std::ranges::find_if(m_context, [address](const CodeContext& context) { return (context.address == address); });
    if (it == m_context.end())
        return std::nullopt;

    return *it;
}

void to_json(nlohmann::json &j, const CachedRomContext &o)
{
    j = toJsonArray(o.context());
}

void fromJson(const nlohmann::json &j, std::string_view path, CachedRomContext &o)
{
    std::vector<CodeContext> contexts;
    fromJsonArray(j, path, contexts);
    o = CachedRomContext(std::move(contexts));
}

class InputBinaryFile
{
    public:
        explicit InputBinaryFile(const std::filesystem::path &path);

        uint8_t readByte();
        uint16_t readWord();
        uint16_t computeCRC16();

        std::string filename() const
        {
            return m_path.filename().string();
        }
        const std::filesystem::path &path() const
        {
            return m_path;
        }
        size_t size() const
        {
            return m_size;
        };
        void seekBeg(size_t pos);

    private:
        std::ifstream m_ifs;
        const std::filesystem::path m_path;
        size_t m_size{ 0 };
};

InputBinaryFile::InputBinaryFile(const std::filesystem::path &path) : m_path(path)
{
    m_ifs.open(path, std::ios::in | std::ios::binary);
    if (!m_ifs)
        throw FileOpenError(path);
    m_ifs.seekg(0, std::ios::end);
    m_size = size_t(m_ifs.tellg());
    m_ifs.seekg(0, std::ios::beg);
}

uint8_t InputBinaryFile::readByte()
{
    char result;
    if (m_ifs.eof())
        throw FileEofError(m_path);
    if (!m_ifs.read(&result, 1))
        throw FileReadError(m_path);

    return uint8_t(result);
}

uint16_t InputBinaryFile::readWord()
{
    auto result = uint16_t(readByte() << 8);
    result |= readByte();
    return result;
}

void InputBinaryFile::seekBeg(size_t pos)
{
    if (!m_ifs.seekg(pos, std::ios::beg))
        throw FileReadError(m_path);
}

uint16_t InputBinaryFile::computeCRC16()
{
    const auto currentPos = size_t(m_ifs.tellg()); // Save current position
    seekBeg(0);
    std::vector<uint8_t> data(m_size);
    if (!m_ifs.read((char *)(&data[0]), data.size()))
        throw FileReadError(m_path);
    seekBeg(currentPos); // Restore position
    CRC16 checksum;
    return checksum.addChunk(data);
}

struct RomCacheRecord
{
    std::string sFilename;
    CachedRomContext context;
    uint16_t checksum{ 0 };
    size_t size{ 0 };
};

void to_json(nlohmann::json &j, const RomCacheRecord &romContext)
{
    j = nlohmann::json();
    j["f"] = romContext.sFilename;
    j["cs"] = romContext.checksum;
    j["s"] = romContext.size;
    j["ctx"] = romContext.context;
}

void fromJson(const nlohmann::json &j, std::string_view path, RomCacheRecord &romContext)
{
    fromJsonObj(j, path, "f", romContext.sFilename);
    fromJsonObj(j, path, "cs", romContext.checksum);
    fromJsonObj(j, path, "ctx", romContext.context);
    fromJsonObj(j, path, "s", romContext.size);
}

void fromJson(const nlohmann::json &j, std::string_view path, std::vector<RomCacheRecord> &romContexts)
{
    fromJsonArray(j, path, romContexts);
}

void to_json(nlohmann::json &j, const std::vector<RomCacheRecord> &contextArray)
{
    j = toJsonArray(contextArray);
}

class RomFileBase
{
    public:
        explicit RomFileBase(std::string_view svFilename) : m_sFilename(svFilename)
        {
        }
        virtual ~RomFileBase() = default;

        virtual bool isRealFile() const = 0;
        virtual uint16_t checksum() const = 0;
        virtual size_t size() const = 0;

        std::string_view filename() const
        {
            return m_sFilename;
        }
        std::vector<CodeContext> readContext(const std::vector<Cheat> &cheats, revision_t revision) const;

    protected:
        virtual std::optional<CodeContext> readCodeContext(const TextualCode &code) const = 0;

    private:
        std::string m_sFilename;
};

std::vector<CodeContext> RomFileBase::readContext(const std::vector<Cheat> &cheats, revision_t revision) const
{
    std::vector<CodeContext> result;

    if (cheats.empty())
        throw RomFileError(filename(), "no cheats to read context");

    for (auto &cheat : cheats)
    {
        auto itCodes = cheat.codes.find(revision);
        assert(itCodes != cheat.codes.end());
        for (auto &code : itCodes->second)
        {
            auto optCodeContext = readCodeContext(code);
            if (!optCodeContext.has_value())
                continue;

            auto it = std::ranges::find_if(result, [address = optCodeContext->address](const CodeContext& ctx)
            { return (ctx.address == address); });
            if (it == result.end())
                result.push_back(std::move(*optCodeContext));
        }
    }
    if (result.empty())
        throw RomFileError(filename(), "context can't be empty");
    return result;
}

class CachedRomFile : public RomFileBase
{
    public:
        explicit CachedRomFile(const RomCacheRecord &record) : RomFileBase(record.sFilename), m_record(record)
        {
        }

        bool isRealFile() const override
        {
            return false;
        }

        uint16_t checksum() const override
        {
            return m_record.checksum;
        }

        size_t size() const override
        {
            return m_record.size;
        }

    protected:
        std::optional<CodeContext> readCodeContext(const TextualCode &code) const override;

    private:
        const RomCacheRecord &m_record;
};

std::optional<CodeContext> CachedRomFile::readCodeContext(const TextualCode &code) const
{
    BinaryCode binCode(code);

    if (binCode.address & 1)
        printWarning(std::format("Code '{}' has odd address {:X}h", code.toString(), binCode.address));

    assert(m_record.size > CODE_CONTEXT_NUM_WORDS);
    if (binCode.address > (m_record.size - (CODE_CONTEXT_MARGIN + 1) * sizeof(uint16_t)))
    {
        printWarning(std::format("Code {} ({}) address is outside ROM size {:X}h", code.toString(), binCode.toString(),
                                 m_record.size));
        return std::nullopt; // Allowed for Sonic 3 + Sonic & Knuckles lock-on cart...
    }

    auto optContext = m_record.context.findByAddress(binCode.address);
    if (!optContext)
        throw RomFileError(
            filename(), std::format("can't read context for code '{}' from cache (rec.size={:06X}, code addr={:06X})",
                                    code.toString(), m_record.size, binCode.address));
    return optContext;
}

class RomFile : public RomFileBase
{
    public:
        explicit RomFile(const std::filesystem::path &path, std::string_view svFilename);

        bool isRealFile() const override
        {
            return true;
        }

        uint16_t checksum() const override
        {
            return m_checksum;
        }

        size_t size() const override
        {
            return m_inputFile.size();
        }

    protected:
        std::optional<CodeContext> readCodeContext(const TextualCode &code) const override;

    private:
        uint16_t computeChecksum() const;
        uint16_t readChecksum() const;
        bool checkIfByteswapped() const;

        bool m_bByteswapped{ false };
        uint16_t m_checksum{ 0 };
        mutable InputBinaryFile m_inputFile;
};

RomFile::RomFile(const std::filesystem::path &path, std::string_view svFilename) :
    RomFileBase(svFilename), m_inputFile(path)
{
    m_bByteswapped = checkIfByteswapped();
    m_checksum = readChecksum();
}

bool RomFile::checkIfByteswapped() const
{
    if (m_inputFile.size() < 0x102)
        throw RomFileError(filename(), std::format("file size ({} Bytes) is too small", m_inputFile.size()));

    m_inputFile.seekBeg(0x100);
    char ch1 = m_inputFile.readByte();
    if (ch1 != 'S' && ch1 != 'E')
        ch1 = m_inputFile.readByte();
    char ch2 = m_inputFile.readByte();
    if (ch1 == 'S' && ch2 == 'E')
        return true;
    else if (ch1 == 'E' && ch2 == 'S')
        return false;

    throw RomFileError(filename(), "file does not appear to be valid MegaDrive ROM !");
}

uint16_t RomFile::computeChecksum() const
{
    size_t len = m_inputFile.size();
    if (len < 0x202 || (len & 1))
        throw RomFileError(filename(), std::format("invalid file size ({})", len));

    uint16_t uChecksum = 0;
    m_inputFile.seekBeg(0x200);
    for (size_t i = 0x200; i < len; i += 2)
    {
        uint16_t w = m_inputFile.readWord();
        uChecksum += m_bByteswapped ? w : _byteswap_ushort(w);
    }
    return uChecksum;
}

std::optional<CodeContext> RomFile::readCodeContext(const TextualCode &code) const
{
    BinaryCode binCode(code);

    if (binCode.address & 1)
        printWarning(std::format("Code '{}' has odd address {:X}h", code.toString(), binCode.address));

    const auto fileSize = m_inputFile.size();
    assert(fileSize > CODE_CONTEXT_NUM_WORDS);
    if (binCode.address > (fileSize - (CODE_CONTEXT_MARGIN + 1) * sizeof(uint16_t)))
    {
        printWarning(std::format("Code {} ({}) address is outside ROM size {:X}h", code.toString(), binCode.toString(),
                                 fileSize));
        return std::nullopt; // Allowed for Sonic 3 + Sonic & Knuckles lock-on cart...
    }
    CodeContext result;
    m_inputFile.seekBeg(binCode.address - CODE_CONTEXT_MARGIN * sizeof(uint16_t));
    result.address = binCode.address;
    for (auto &value : result.values)
    {
        value = m_inputFile.readWord();
        value = m_bByteswapped ? value : _byteswap_ushort(value);
    }
    return result;
}

uint16_t RomFile::readChecksum() const
{
    if (m_inputFile.size() < 0x18E + 2)
        throw RomFileError(filename(), std::format("file size is too small ({})", m_inputFile.size()));
    m_inputFile.seekBeg(0x18E);

    uint16_t checksum = m_inputFile.readWord();
    if (!m_bByteswapped)
        checksum = _byteswap_ushort(checksum);

    if (checksum)
        return checksum;

    checksum = computeChecksum();
    if (!checksum)
        throw RomFileError(filename(), "header and actual checksums are both zero");

    printWarning(std::format("\"{}\": Checksum is zero in header, actual is {:04X}", m_inputFile.filename(), checksum));
    return checksum;
}

class OutputBinaryFile
{
    public:
        explicit OutputBinaryFile(const std::filesystem::path &path);

        void writeByte(uint8_t value);
        void writeCode(const TextualCode &code);
        void writeWord(size_t value);
        void writeCompactWord(size_t value);
        void writeString(std::string_view svText);

        void rewind();

        size_t size() const;

    private:
        const std::filesystem::path m_path;
        mutable std::ofstream m_ofs;
};

OutputBinaryFile::OutputBinaryFile(const std::filesystem::path &path) : m_path(path)
{
    auto status = std::filesystem::status(path);
    m_ofs.open(path, std::ios::out | std::ios::binary);
    if (!m_ofs)
        throw FileCreateError(path);
    if (status.type() == std::filesystem::file_type::not_found)
        std::cout << std::format("Created binary file \"{}\"...", path.string()) << std::endl;
    else
        printWarning(std::format("Overwritten file \"{}\"...", path.string()));
    m_ofs.seekp(0);
}

size_t OutputBinaryFile::size() const
{
    const auto pos = m_ofs.tellp();
    return (pos != std::streampos(-1) ? size_t(pos) : 0);
}

void OutputBinaryFile::rewind()
{
    m_ofs.seekp(0);
    if (!m_ofs)
        throw FileWriteError(m_path);
}

void OutputBinaryFile::writeByte(uint8_t value)
{
    m_ofs.put(char(value));
    if (!m_ofs)
        throw FileWriteError(m_path);
}

void OutputBinaryFile::writeWord(size_t value)
{
    if (value > 0xffff)
        throw std::out_of_range(std::format("Value {} is too big to be written as word", value));
    writeByte(uint8_t(value >> 8));
    writeByte(uint8_t(value));
}

void OutputBinaryFile::writeCompactWord(size_t value)
{
    if (value >= 0x8000)
        throw std::out_of_range(std::format("Value {} is too big to be written as compact word", value));
    if (value <= 0x7f)
    {
        writeByte(uint8_t(value));
        return;
    }
    writeByte(uint8_t((value >> 8) | 0x80));
    writeByte(uint8_t(value & 0xff));
}

void OutputBinaryFile::writeString(std::string_view svText)
{
    m_ofs.write(svText.data(), svText.size());
    m_ofs.put('\0');
    if (!m_ofs)
        throw FileWriteError(m_path);
}

void OutputBinaryFile::writeCode(const TextualCode &code)
{
    for (unsigned i = 0; i < TEXTUAL_CODE_LEN; i++)
        writeByte(code[i]);
}

class OutputTextFile
{
    public:
        explicit OutputTextFile(const std::filesystem::path &path);
        virtual ~OutputTextFile() = default;

        void writeLine(std::string_view sv);
        void write(std::string_view sv);

        static const std::string_view HEADER_STRING;

    protected:
        std::ofstream &stream()
        {
            return m_ofs;
        }

    private:
        std::ofstream m_ofs;
};

const std::string_view OutputTextFile::HEADER_STRING =
    "/* AUTOMATICALLY GENERATED FILE. DO NOT EDIT */\n/* Generated by GenieTool */\n\n";

OutputTextFile::OutputTextFile(const std::filesystem::path &path)
{
    auto status = std::filesystem::status(path);
    m_ofs.open(path, std::ios::out);
    if (m_ofs.fail())
        throw FileCreateError(path);

    if (status.type() == std::filesystem::file_type::not_found)
        std::cout << "Created output file \"" << path.string() << "\"" << std::endl;
    else
        printWarning(std::format("Overwritten file \"{}\"", path.string()));
}

void OutputTextFile::writeLine(std::string_view sv)
{
    m_ofs << sv << "\n";
}

void OutputTextFile::write(std::string_view sv)
{
    m_ofs << sv;
}

class OutputResourceFile : public OutputTextFile
{
    public:
        using OutputTextFile::OutputTextFile;

        void writeRecord(std::string_view svResourceName, const std::filesystem::path &filename);
};

void OutputResourceFile::writeRecord(std::string_view svResourceName, const std::filesystem::path &filename)
{
    stream() << "BIN " << svResourceName << ' ' << filename.string() << " 2 2 0 1 near\n";
}

class OutputHeaderFile : public OutputTextFile
{
    public:
        explicit OutputHeaderFile(const std::filesystem::path &path) :
            OutputTextFile(path), m_sName(makeTokenForPreprocessor(path))
        {
            stream() << HEADER_STRING << "#ifndef " << m_sName
                     << "\n"
                     "#define "
                     << m_sName << "\n\n";
        }

        ~OutputHeaderFile() override
        {
            auto &ofs = stream();
            if (!ofs.is_open())
                return;
            try
            {
                ofs << "\n#endif /* " << m_sName << " */";
            }
            catch (...)
            {
                printError("Exception in ~OutputHeaderFile()");
            }
        }

    private:
        // For use with C preprocessor directives #ifndef ______ , # define _____
        static std::string makeTokenForPreprocessor(const std::filesystem::path &path);

        std::string m_sName;
};

std::string OutputHeaderFile::makeTokenForPreprocessor(const std::filesystem::path &path)
{
    auto filename = path.filename().string();
    for (auto &ch : filename)
    {
        if (std::isalpha(uchar(ch)))
            ch = char(std::toupper(uchar(ch)));
        else if (!std::isdigit(uchar(ch)))
            ch = '_';
    }
    return std::format("_{}_", filename);
}

class OutputSourceFile : public OutputTextFile
{
    public:
        explicit OutputSourceFile(const std::filesystem::path &path) : OutputTextFile(path)
        {
            stream() << HEADER_STRING;
        }
};

struct TocRecord
{
    std::set<uint16_t> checksums;
    uint8_t revisionNumber{ 0 };
    std::string title;
    std::string gameTitle;

    TocRecord() = default;
    TocRecord(const TocRecord &) = default;
    TocRecord(TocRecord &&) noexcept = default;

    TocRecord &operator=(const TocRecord &) = default;

    void write(OutputSourceFile &file) const
    {
        file.writeLine(std::format("{{{},{}}},", revisionNumber, title));
    }

    static std::string_view name()
    {
        return "TocRecord";
    }

    static void writeDeclaration(OutputHeaderFile &file)
    {
        file.write("struct ");
        file.writeLine(name());
        file.writeLine("{");
        file.writeLine("\tunsigned char rev;");
        file.writeLine("\tconst unsigned char *p_data;");
        file.writeLine("};");
    }
};

struct ChecksumLutRecord
{
    uint16_t checksum{ 0 };
    size_t tocIndex{ 0 };

    void write(OutputSourceFile &file) const
    {
        file.writeLine(std::format("{{0x{:04X},{}}},", checksum, tocIndex));
    }

    static std::string_view name()
    {
        return "ChecksumLutRecord";
    }

    static void writeDeclaration(OutputHeaderFile &file)
    {
        file.write("struct ");
        file.writeLine(name());
        file.writeLine("{");
        file.writeLine("\tunsigned short checksum;");
        file.writeLine("\tunsigned int index;");
        file.writeLine("};");
    }
};

template<>
void fromJson(const nlohmann::json &j, std::string_view path, std::filesystem::path &o)
{
    std::string sValue;
    fromJson(j, path, sValue);
    o = std::filesystem::path(sValue);
}

template<>
void fromJson(const nlohmann::json &j, std::string_view path, PathSet &o)
{
    fromJsonSet(j, path, o);
}

template<>
void fromJson(const nlohmann::json &j, std::string_view path, char &o)
{
    std::string str;
    fromJson(j, path, str);
    if (str.length() != 1)
        throw json_parse_error(path, std::format("'{}' is expected to be single character", str));
    o = str[0];
}

template<>
void fromJson(const nlohmann::json &j, std::string_view path, std::set<char> &o)
{
    fromJsonSet(j, path, o);
}

template<>
void fromJson(const nlohmann::json &j, std::string_view path, std::vector<DisjointRanges> &o)
{
    fromJsonArray(j, path, o);
}

struct CheatData
{
    std::optional<unsigned int> optNumber; // is 1-based
    std::optional<revision_t> optRevision;
    std::string description;
    std::vector<TextualCode> codes;
};

template<>
void fromJson(const nlohmann::json &j, std::string_view path, CheatData &o)
{
    o.optNumber = fromJsonObjOpt<unsigned>(j, path, "n");
    o.optRevision = fromJsonObjOpt<revision_t>(j, path, "r");

    const std::regex delim("[\\+,;|]");
    for (auto it = j.cbegin(); it != j.cend(); it++)
    {
        if (it.key() == "n" || it.key() == "r")
            continue;

        const auto &sCodes = it.key();
        const std::sregex_token_iterator end;
        for (std::sregex_token_iterator itRegex(sCodes.begin(), sCodes.end(), delim, /*field splitting */ -1);
             itRegex != end; ++itRegex)
            o.codes.emplace_back(TextualCode({ &itRegex->first[0], size_t(itRegex->length()) }));
        if (o.codes.empty())
            throw json_parse_error(path, std::format("invalid cheat codes \"{}\"", sCodes));
        if (o.codes.size() > MAX_CHEAT_CODES)
            throw json_parse_error(
                path, std::format("too many codes for one cheat ({}), maximum ({})", o.codes.size(), MAX_CHEAT_CODES));
        o.description = it.value();
    }
}

void fromJson(const nlohmann::json &j, std::string_view path, std::vector<Cheat> &o, bool bNumbersExpected,
              const std::set<revision_t> &revisions)
{
    o.clear();

    size_t index = 0;
    unsigned cheatNumber = 1;
    for (auto jit = j.begin(); jit != j.end(); cheatNumber++)
    {
        std::optional<std::string> optDescription;
        Cheat cheat;
        for (size_t irev = 0; irev < revisions.size(); irev++, index++, ++jit)
        {
            CheatData cheatData;
            fromJson(*jit, std::format("{}[{}]", path, index), cheatData);

            if (!bNumbersExpected)
            {
                if (cheatData.optNumber.has_value())
                    bNumbersExpected = true;
                else
                    cheatData.optNumber = cheatNumber;
            }
            if (bNumbersExpected && cheatNumber != cheatData.optNumber.value())
                throw json_parse_error(path, std::format("invalid cheat number {}, expected to be {}",
                                       cheatData.optNumber.value(), cheatNumber));
            if (cheatData.optRevision.has_value() && !revisions.contains(cheatData.optRevision.value()))
                throw json_parse_error(path, std::format("invalid revision '{}', expected to be one of {}",
                                       cheatData.optRevision.value(), toString(revisions)));

            if (optDescription.has_value())
            {
                if (!cheatData.description.empty() && optDescription.value() != cheatData.description)
                {
                    throw json_parse_error(path, std::format("invalid description '{}', expected to be empty or '{}'",
                                           cheatData.description, optDescription.value()));
                }
            }
            else
            {
                if (!cheatData.description.empty())
                    optDescription = cheatData.description;
            }

            auto revision = cheatData.optRevision.value_or(DEFAULT_REV);
            if (!cheat.codes.try_emplace(revision).second)
                throw json_parse_error(path, std::format("duplicate cheat revision '{}'", revision));
            cheat.codes[revision] = std::move(cheatData.codes);
        }
        if (!optDescription.has_value())
            throw json_parse_error(path, "cheat has not description");
        cheat.description = optDescription.value();
        if (cheat.description.length() > MAX_DESCRIPTION_LEN)
            printWarning(std::format("\"{}\" is too long, will be truncated to {} symbols", cheat.description,
                                     MAX_DESCRIPTION_LEN));
        if (cheat.codes.size() != revisions.size())
            throw json_parse_error(path,
                                   std::format("a cheat \"{}\" is not defined for all revisions", cheat.description));
        o.emplace_back(std::move(cheat));
    }

    if (o.empty())
        throw json_parse_error(path, "no cheats");
}

template<>
void fromJson(const nlohmann::json &j, std::string_view path, std::pair<revision_t, std::filesystem::path> &o)
{
    o.first = DEFAULT_REV;
    o.second.clear();

    if (j.empty())
        throw json_parse_error(path, "object is empty");
    if (j.size() > 1)
        throw json_parse_error(path, std::format("invalid object size ({}), expected to be 1", j.size()));

    auto it = j.cbegin();
    const auto &key = it.key();
    if (key.length() != 1)
        throw json_parse_error(path, std::format("revision name '{}' expected to be single character", key));
    o.first = key[0];
    o.second = std::string(it.value());
    if (o.second.empty())
        throw json_parse_error(path, "empty path value");
}

void fromJson(const nlohmann::json &j, std::string_view path, std::map<revision_t, PathSet> &o,
              const std::set<revision_t> &revisions)
{
    o.clear();
    size_t index = 0;
    if (!j.is_array())
        throw json_parse_error(path, "is not an array");
    for (const auto &jElement : j)
    {
        std::string itemPath = std::format("{}[{}]", path, index);
        std::pair<revision_t, std::filesystem::path> item;
        fromJson(jElement, itemPath, item);
        if (!revisions.contains(item.first))
            throw json_parse_error(itemPath, std::format("invalid revision '{}', expected to be one of {}", item.first,
                                   toString(revisions)));
        if (!o.try_emplace(item.first).second)
            throw json_parse_error(itemPath, std::format("only one path per revision '{}' is supported", item.first));
        o[item.first].insert(std::move(item.second));
        index++;
    }
}

std::pair<revision_t, TextualCode> fromJson(const nlohmann::json &j, std::string_view path)
{
    if (j.empty())
        throw json_parse_error(path, "object is empty");
    if (j.size() > 1)
        throw json_parse_error(path, std::format("invalid object size ({}), expected to be 1", j.size()));

    auto it = j.cbegin();
    const auto &key = it.key();
    if (key.length() != 1)
        throw json_parse_error(path, std::format("revision name '{}' expected to be single character", key));
    return std::pair<revision_t, TextualCode>(key[0], std::string(it.value()));
}

void fromJson(const nlohmann::json &j, std::string_view path, std::map<revision_t, TextualCode> &o,
              const std::set<revision_t> &revisions)
{
    o.clear();
    size_t index = 0;
    if (!j.is_array())
        throw json_parse_error(path, "is not an array");
    for (const auto &jElement : j)
    {
        std::string itemPath = std::format("{}[{}]", path, index);
        auto item = fromJson(jElement, itemPath);
        if (!revisions.contains(item.first))
        {
            throw json_parse_error(itemPath, std::format("invalid revision '{}', expected to be one of {}", item.first,
                                   toString(revisions)));
        }
        if (!o.insert(item).second)
            throw json_parse_error(itemPath, std::format("duplicate item for rveisions '{}'", item.first));
        index++;
    }
}

struct GameRecordData
{
    GameRecordData() = default;
    GameRecordData(GameRecordData &&other) noexcept = default;

    std::string title;
    std::set<revision_t> revisions;
    std::set<region_t> regions;
    std::vector<DisjointRanges> mutexes;
    std::vector<Range> sets;
    std::map<revision_t, TextualCode> masterCodes;
    std::map<revision_t, PathSet> files;
    PathSet otherFiles;
    std::vector<Cheat> cheats;
};

class GameRecord
{
    public:
        GameRecord() = default;
        GameRecord(GameRecord &&game) noexcept = default;
        GameRecord(GameRecordData &&data, std::map<revision_t, std::set<uint16_t>> &&checksums) noexcept :
            m_data(std::move(data)), m_checksums(std::move(checksums))
        {
        }

        GameRecord &operator=(GameRecord &&other) noexcept = default;

        void writeGameRecord(OutputBinaryFile &file) const;
        std::vector<TocRecord> makeTocRecords() const;
        size_t numberOfCheats() const
        {
            return m_data.cheats.size();
        }

        std::string makeResourceName() const;
        std::filesystem::path makeFileName() const;
        std::string makeUniqueTitle() const;

        static std::string makeUniqueTitle(std::string_view svTitle, const std::set<region_t> &regions);

    private:
        GameRecordData m_data;
        std::map<revision_t, std::set<uint16_t>> m_checksums;
};

/* ******************** Format description ********************
'SIZE' is 1 or 2 Bytes; if first byte's value is >= '0x80',
         then first byte is bits [6:0] of MSB and second byte is LSB
'STRING8' string with fixed size, NOT zero-terminated
'ZTSTRING' zero-terminated string
'word' is 2 byte, Big-Endian value
[...] - optional field

flags : byte (bit 0 - master code flag,
              bits [3:1] - number of mutually exclusive codes,
              bits [7:4] - number of codesets);
number_of_cheats : SIZE;
number_of_revisions : byte;
[
    array {
        from.begin : word
        from.end :word
        to.begin : word
        to.end : word
    } of (number of mutually exclusive codes)
];
[
    array {
        codes.begin : word
        codes.end : word
    } of (number of code sets);
]
array {cheat_description : ZTSTRING} of (number of cheats);
array {
    [
        {
            master code : STRING8
            '\0' : byte
        }
    ]
    array {
        cheat code #1 : STRING8,
        cheat code #2 : STRING8,
        ....
        '\0' : byte
    } of (number of cheats);
} of (number of revisions, at least one - default revision);
*************************************************************** */

void GameRecord::writeGameRecord(OutputBinaryFile &file) const
{
    uint8_t flags = 0;

    if (!m_data.masterCodes.empty())
        flags |= 1;
    flags |= uint8_t(m_data.mutexes.size() << 1);
    flags |= uint8_t(m_data.sets.size() << 4);

    file.writeByte(flags);
    file.writeCompactWord(uint16_t(m_data.cheats.size()));
    file.writeByte(uint8_t(m_data.revisions.size()));

    for (auto& [from, to] : m_data.mutexes)
    {
        file.writeWord(from.from);
        file.writeWord(from.to);
        file.writeWord(to.from);
        file.writeWord(to.to);
    }
    for (auto &codes : m_data.sets)
    {
        file.writeWord(codes.from);
        file.writeWord(codes.to);
    }

    for (auto &cheat : m_data.cheats)
        file.writeString(cheat.description);

    for (auto rev : m_data.revisions)
    {
        // Master code (if there's one) goes first
        if (!m_data.masterCodes.empty())
        {
            auto it = m_data.masterCodes.find(rev);
            assert(it != m_data.masterCodes.end());
            file.writeCode(it->second);
            file.writeString("");
        }

        for (auto &cheat : m_data.cheats)
        {
            auto it = cheat.codes.find(rev);
            assert(it != cheat.codes.end());
            for (auto &code : it->second)
                file.writeCode(code);
            file.writeString("");
        }
    }
}

std::string GameRecord::makeResourceName() const
{
    std::string sResult;
    sResult.reserve(m_data.title.length() + 2);
    sResult += '_';
    for (auto ch : m_data.title)
    {
        if (std::isalpha(uchar(ch)) || std::isdigit(uchar(ch)))
            sResult += ch;
        else
            sResult += '_';
    }
    sResult += '_';

    if (m_data.regions.empty())
        return sResult;

    for (const auto region : m_data.regions)
        sResult += region;
    sResult += '_';
    return sResult;
}

std::filesystem::path GameRecord::makeFileName() const
{
    auto result(m_data.title);
    for (auto &ch : result)
    {
        if (std::isspace(uchar(ch)))
            ch = '_';
    }
    if (!m_data.regions.empty())
    {
        result += '_';
        for (auto region : m_data.regions)
            result += char(region);
    }
    return std::filesystem::path(result + ".bin");
}

std::string GameRecord::makeUniqueTitle() const
{
    return makeUniqueTitle(m_data.title, m_data.regions);
}

std::string GameRecord::makeUniqueTitle(std::string_view svTitle, const std::set<region_t> &regions)
{
    std::string result(svTitle);

    if (regions.empty())
        return result;
    result.reserve(result.length() + regions.size() + 3);
    result += " (";
    for (auto region : regions)
        result += char(region);
    result += ')';
    return result;
}

std::vector<TocRecord> GameRecord::makeTocRecords() const
{
    std::vector<TocRecord> result;
    auto resName = makeResourceName();
    unsigned nRevision = 0;
    for (auto& [rev, checksumsSet] : m_checksums)
    {
        TocRecord record;
        record.title = resName;
        record.gameTitle = makeUniqueTitle();
        record.checksums = checksumsSet;
        record.revisionNumber = uint8_t(nRevision);
        result.emplace_back(std::move(record));
        nRevision++;
    }
    return result;
}

template<>
void fromJson(const nlohmann::json &j, std::string_view path, GameRecordData &data)
{
    fromJsonObj(j, path, "title", data.title);
    if (data.title.empty())
        throw json_parse_error(path, "game title is empty");
    printNotice(std::format("> \"{}\"...", data.title));

    fromJsonObjOpt(j, path, "revisions", data.revisions);
    if (data.revisions.empty())
        data.revisions.insert(DEFAULT_REV);
    if (data.revisions.size() > MAX_REVISIONS)
    {
        throw json_parse_error(
            path, std::format("Too many revisions ({}), max. allowed {}", data.revisions.size(), MAX_REVISIONS));
    }
    for (const auto revision : data.revisions)
    {
        if (!std::isalnum(unsigned(revision)) && revision != DEFAULT_REV)
        {
            throw json_parse_error(path, "revisions",
                                   std::format("{} is expected to be alphanumeric character", makePrintable(revision)));
        }
    }

    fromJsonObjOpt(j, path, "regions", data.regions);
    for (const auto region : data.regions)
    {
        if (!std::isalpha(unsigned(region)))
        {
            throw json_parse_error(path, "regions",
                                   std::format("{} is expected to be alphabetic character", makePrintable(region)));
        }
    }
    fromJsonObjOpt(j, path, "mutexes", data.mutexes);
    if (data.mutexes.size() > MAX_MUTEX_CODES)
        throw json_parse_error(path, std::format("Too many mutually exclusive codes ({}), max {} is supported",
                               data.mutexes.size(), MAX_MUTEX_CODES));
    for (auto &mutex : data.mutexes)
        mutex.offset(-1); // Convert from 1-based cheat numbers to indexes

    fromJsonObjOpt(j, path, "sets", data.sets);
    if (data.sets.size() > MAX_CODE_SETS)
        throw json_parse_error(
            path, std::format("Too many code sets ({}), max {} is supported", data.sets.size(), MAX_CODE_SETS));
    for (auto &set : data.sets)
        set.offset(-1); // Convert from 1-based cheat numbers to indexes

    if (data.revisions.size() == 1)
    {
        if (j.contains("revFiles"))
            throw json_parse_error(path, "revFiles", "is unexpected");
        if (j.contains("masters"))
            throw json_parse_error(path, "masters", "is unexpected");

        // Read single master code (if it's present)
        auto optMasterCode = fromJsonObjOpt<std::string>(j, path, "master");
        if (optMasterCode.has_value())
            data.masterCodes.insert({ DEFAULT_REV, TextualCode(optMasterCode.value()) });

        // Read path to ROM file or files
        auto &files = data.files.insert({ DEFAULT_REV, { } }).first->second;
        fromJsonObjOpt(j, path, "files", files);
        auto optFile = fromJsonObjOpt<std::filesystem::path>(j, path, "file");
        if (optFile.has_value())
        {
            if (!files.empty())
                printWarning(std::format("{}: both '.file' and '.files' are set, values will be merged", path));
            if (!files.insert(optFile.value()).second)
                throw json_parse_error(path, std::format("duplicate file path \"{}\"", optFile.value().string()));
        }
        if (files.empty())
            throw json_parse_error(path, "no files are set");

        fromJsonObjOpt(j, path, "otherFiles", data.otherFiles);

        if (files.size() > 1 && !data.otherFiles.empty())
            throw json_parse_error(path, "both '.files' and '.otherFile' are set");
    }
    else
    {
        if (j.contains("files"))
            throw json_parse_error(path, "files", "is unexpected");
        if (j.contains("file"))
            throw json_parse_error(path, "file", "is unexpected");

        if (j.contains("masters"))
            fromJsonObj(j, path, "masters", data.masterCodes, data.revisions);

        fromJsonObj(j, path, "revFiles", data.files, data.revisions);
        fromJsonObjOpt(j, path, "otherFiles", data.otherFiles);
    }

    fromJsonObj(j, path, "cheats", data.cheats, (!data.sets.empty() || !data.mutexes.empty()), data.revisions);
    for (const auto &range : data.mutexes)
    {
        if (range.first.to >= data.cheats.size() || range.second.to >= data.cheats.size())
            throw json_parse_error(path, std::format("mutually exclusive range ({}) is out of bounds ({})",
                                   range.toString(), data.cheats.size()));
    }
    for (const auto &range : data.sets)
    {
        if (range.to >= data.cheats.size())
            throw json_parse_error(
                path, std::format("code sets range ({}) is out of bounds ({})", range.to, data.cheats.size()));
    }

    // Check for other unrecognized fields
    for (auto it = j.cbegin(); it != j.cend(); it++)
    {
        static const std::unordered_set<std::string_view> possibleKeys{ "title",  "revisions", "regions", "mutexes",
                "sets",   "file",      "files",   "otherFiles",
                "cheats", "master",    "masters", "revFiles" };
        if (!possibleKeys.contains(it.key()))
            printWarning(std::format("Unrecognized key \"{}\"", it.key()));
    }
}

class RomFilesSet
{
    public:
        RomFilesSet(const RomFilesSet &) = delete;
        RomFilesSet &operator=(const RomFilesSet &) = delete;

        explicit RomFilesSet(const std::filesystem::path &romsBaseFolder, const std::filesystem::path &cacheFile);

        std::unique_ptr<RomFileBase> getRomFile(const std::filesystem::path &filename) const;
        void markChecksumAsUsed(uint16_t checksum, std::string_view svTitle);
        void markFileAsUsed(const std::filesystem::path &filename);
        void addToCache(const std::filesystem::path &filename, size_t size, uint16_t checksum,
                        const std::vector<CodeContext> &context);
        void saveRomContextCache() const;

        GameRecord createGameRecord(GameRecordData &&data);

    private:
        std::filesystem::path m_romsBaseFolder;
        std::map<uint16_t, std::vector<std::string>> m_checksumToUses;
        PathSet m_usedFileNames;
        std::vector<RomCacheRecord> m_romsCache;
        std::filesystem::path m_cacheFile;
};

RomFilesSet::RomFilesSet(const std::filesystem::path &romsBaseFolder, const std::filesystem::path &cacheFile) :
    m_romsBaseFolder(romsBaseFolder), m_cacheFile(cacheFile)
{
    if (romsBaseFolder.empty() && cacheFile.empty())
        throw std::invalid_argument("Both base ROM folder and cache file paths are empty");

    if (!romsBaseFolder.empty() && !std::filesystem::exists(romsBaseFolder))
        throw std::invalid_argument(std::format("Folder \"{}\" does not exist", romsBaseFolder.string()));

    if (m_cacheFile.empty())
        return;

    std::cout << "Loading cache file \"" << m_cacheFile.string() << "\"..." << std::endl;

    std::ifstream ifs(m_cacheFile, std::ios::in);
    if (ifs.fail())
    {
        printWarning(std::format("File \"{}\" does not exist, will be created", m_cacheFile.string()));
        return;
    }

    auto j = nlohmann::json::parse(ifs);
    fromJsonObj(j, "{}", "cache", m_romsCache);
}

void RomFilesSet::markChecksumAsUsed(uint16_t checksum, std::string_view svTitle)
{
    auto [it, result] = m_checksumToUses.try_emplace(checksum);
    if (result)
    {
        it->second.emplace_back(svTitle);
        return;
    }
    std::string sUsedByTitles;
    for (const auto &title : it->second)
    {
        if (title == svTitle)
            return; // Probably the very same files with different names for single game
        sUsedByTitles += title + ',';
    }
    assert(!sUsedByTitles.empty());
    sUsedByTitles.resize(sUsedByTitles.length() - 1);

    printWarning(std::format("Checksum {:04X} is already used by {}", checksum, sUsedByTitles));
    if ((it->second.size() - 1) > MAX_CHECKSUM_COLLISIONS)
    {
        throw std::out_of_range(std::format("Too many collisions for checksum {:04X}, max allowed ({})", checksum,
                                            MAX_CHECKSUM_COLLISIONS));
    }
    it->second.emplace_back(svTitle);
}

void RomFilesSet::markFileAsUsed(const std::filesystem::path &filename)
{
    if (!m_usedFileNames.insert(filename).second)
        throw RomFileError(filename.string(), "is already referenced");
}

std::unique_ptr<RomFileBase> RomFilesSet::getRomFile(const std::filesystem::path &filename) const
{
    if (const auto fullPath = m_romsBaseFolder / filename; std::filesystem::exists(fullPath))
        return std::make_unique<RomFile>(fullPath, filename.string());

    auto it = std::ranges::find_if(m_romsCache, [&filename](const RomCacheRecord& record)
    { return (record.sFilename == filename.string()); });
    if (it != m_romsCache.end())
        return std::make_unique<CachedRomFile>(*it);

    throw RomFileError(filename.string(), "file not found on disk neither in cache");
}

void RomFilesSet::addToCache(const std::filesystem::path &filename, size_t size, uint16_t checksum,
                             const std::vector<CodeContext> &context)
{
    auto it = std::ranges::find_if(m_romsCache, [sFilename = filename.string()](const RomCacheRecord& cacheRecord)
    { return (sFilename == cacheRecord.sFilename); });
    if (it != m_romsCache.end())
    {
        it->context.update(context);
        it->checksum = checksum;
        it->size = size;
        return;
    }

    m_romsCache.emplace_back(filename.string(), CachedRomContext(context), checksum, size);
    std::cout << "Cached ROM contex for file \"" << filename.string() << "\"" << std::endl;
}

void RomFilesSet::saveRomContextCache() const
{
    if (m_cacheFile.empty())
        return;

    std::cout << "Saving ROM context cache to file \"" << m_cacheFile.string() << "\"..." << std::endl;

    std::ofstream ofs;
    ofs.open(m_cacheFile, std::ios::out);
    if (ofs.fail())
        throw FileCreateError(m_cacheFile);

    auto j = nlohmann::json();
    j["cache"] = m_romsCache;
    ofs << j.dump();

    std::cout << "Done." << std::endl;
}

GameRecord RomFilesSet::createGameRecord(GameRecordData &&data)
{
    std::map<revision_t, std::set<uint16_t>> checksums;

    auto fnParseOtherFiles = [&data, this, &checksums](revision_t revision, const std::vector<CodeContext> &mainContext,
                             std::string_view svTitle)
    {
        for (const auto &filename : data.otherFiles)
        {
            markFileAsUsed(filename);
            const auto ptrRom = getRomFile(filename);
            assert(ptrRom);
            const auto context = ptrRom->readContext(data.cheats, revision);
            const auto checksum = ptrRom->checksum();
            if (ptrRom->isRealFile())
                addToCache(filename, ptrRom->size(), checksum, context);

            if (context != mainContext)
                continue;

            printNotice(std::format("Compatible ROM: \"{}\"", filename.string()));
            checksums[revision].insert(checksum);
            markChecksumAsUsed(checksum, svTitle);
        }
    };

    const std::string title = GameRecord::makeUniqueTitle(data.title, data.regions);
    for (const auto revision : data.revisions)
    {
        if (revision != DEFAULT_REV)
            std::cout << "Processing revision '" << revision << "'..." << std::endl;

        checksums.try_emplace(revision);
        const auto &files = data.files[revision];

        for (const auto &filename : files)
        {
            markFileAsUsed(filename);
            const auto ptrRom = getRomFile(filename);
            assert(ptrRom);
            const auto context = ptrRom->readContext(data.cheats, revision);
            const auto checksum = ptrRom->checksum();
            if (ptrRom->isRealFile())
                addToCache(filename, ptrRom->size(), checksum, context);

            markChecksumAsUsed(checksum, title);
            checksums[revision].insert(checksum);
            if (files.size() > 1)
                continue; // No other files are allowed

            fnParseOtherFiles(revision, context, title);
        }
    }
    return GameRecord(std::move(data), std::move(checksums));
}

struct Database
{
    std::string sVersion;
    std::vector<GameRecord> records;
};

void fromJson(const nlohmann::json &j, std::string_view path, std::vector<GameRecord> &o, RomFilesSet &romSet)
{
    o.clear();
    size_t index = 0;
    for (const auto &jItem : j)
    {
        GameRecordData recordData;
        fromJson(jItem, std::format("{}[{}]", path, index), recordData);
        auto record = romSet.createGameRecord(std::move(recordData));
        o.emplace_back(std::move(record));
        index++;
    }
}

void fromJson(const nlohmann::json &j, std::string_view path, Database &o, RomFilesSet &romSet)
{
    fromJsonObj(j, path, "version", o.sVersion);
    fromJsonObj(j, path, "records", o.records, romSet);
}

struct Paths
{
    std::filesystem::path projectFolder;
    std::filesystem::path romsFolder;
    std::filesystem::path inputFile;
    std::filesystem::path cacheFile;

    std::filesystem::path resourceFile;
    std::filesystem::path resourceBinSubFolder;
    std::filesystem::path includeFile;
    std::filesystem::path sourceFile;
    std::filesystem::path titlesFile;
};

struct InputParameters
{
    std::string projectFolder;
    std::string romsFolder;
    std::string inputFile;
    std::string cacheFile;
    std::string name;
};

class DatabaseCreator
{
    public:
        explicit DatabaseCreator(const InputParameters &params);
        int generate() const;

    private:
        void createOutputFiles(const Database &db) const;
        Database loadCodeDatabase(RomFilesSet &files) const;

        static void createSourceFile(const std::filesystem::path &filepath, const std::filesystem::path &includeFile,
                                     const std::filesystem::path &resourceFile, const std::vector<TocRecord> &toc,
                                     const std::vector<ChecksumLutRecord> &lut);
        static size_t createTitlesFile(const std::filesystem::path &path, const std::vector<TocRecord> &toc);
        static size_t createGameRecordFile(const std::filesystem::path &filepath, const GameRecord &record);
        static uint16_t computeFileCRC16(const std::filesystem::path &filepath);
        static void createIncludeFile(const std::filesystem::path &filepath, size_t tocSize, size_t lutSize,
                                      size_t numCheats, std::string_view svVersion);

        static std::vector<ChecksumLutRecord> makeChecksumLut(const std::vector<TocRecord> &toc);

        Paths m_paths;
};

DatabaseCreator::DatabaseCreator(const InputParameters &params)
{
    m_paths.inputFile = params.inputFile;
    m_paths.romsFolder = params.romsFolder;
    m_paths.projectFolder = params.projectFolder;
    m_paths.cacheFile = params.cacheFile;

    if (m_paths.projectFolder.empty())
        throw std::invalid_argument("Project base folder path can't be empty!");
    if (m_paths.romsFolder.empty())
        throw std::invalid_argument("ROMs base folder path can't be empty!");
    if (m_paths.inputFile.empty())
        throw std::invalid_argument("Input file path can't be empty!");

    if (!std::filesystem::exists(m_paths.projectFolder))
        throw std::invalid_argument(
            std::format("Project folder \"{}\" does not exist!", m_paths.projectFolder.string()));

    for (const auto &subdir : { INC_SUBDIR, SRC_SUBDIR, RES_SUBDIR })
    {
        const auto subDirPath = m_paths.projectFolder / subdir;
        if (!std::filesystem::exists(subDirPath))
            throw std::invalid_argument(std::format("Project subfolder \"{}\" does not exist!", subDirPath.string()));
    }

    const auto name = params.name.empty() ? m_paths.inputFile.stem().string() : params.name;
    m_paths.resourceFile = m_paths.projectFolder / RES_SUBDIR / (name + ".res");
    m_paths.sourceFile = m_paths.projectFolder / SRC_SUBDIR / (name + "_toc.c");
    m_paths.includeFile = m_paths.projectFolder / INC_SUBDIR / (name + "_toc.h");
    m_paths.resourceBinSubFolder = name;
    m_paths.titlesFile = m_paths.projectFolder / RES_SUBDIR / (name + "_titles.bin");
}

Database DatabaseCreator::loadCodeDatabase(RomFilesSet &romSet) const
{
    std::cout << "Loading code database from \"" << m_paths.inputFile.string() << "\"..." << std::endl;

    std::ifstream ifs(m_paths.inputFile.c_str(), std::ios::in);
    if (ifs.fail())
        throw FileOpenError(m_paths.inputFile);

    try
    {
        Database db;
        auto j = nlohmann::json::parse(ifs);
        fromJson(j, "{database}", db, romSet);
        printNotice("Successfully parsed!");
        std::cout << "Codes for a total of " << db.records.size() << " games loaded." << std::endl;
        return db;
    }
    catch (const std::exception &ex)
    {
        printError(std::format("Failed to parse database JSON: {}", ex.what()));
        return Database();
    }
}

std::vector<ChecksumLutRecord> DatabaseCreator::makeChecksumLut(const std::vector<TocRecord> &toc)
{
    std::vector<ChecksumLutRecord> lut;
    lut.reserve(toc.size());

    for (size_t i = 0; i < toc.size(); i++)
    {
        for (auto checksum : toc[i].checksums)
            lut.emplace_back(checksum, i);
    }
    std::ranges::sort(lut, [](const ChecksumLutRecord& elem1, const ChecksumLutRecord& elem2)
    { return elem1.checksum < elem2.checksum; });
    return lut;
}

void DatabaseCreator::createOutputFiles(const Database &db) const
{
    std::cout << "Creating output files..." << std::endl;

    const auto absBinFolderPath = m_paths.projectFolder / RES_SUBDIR / m_paths.resourceBinSubFolder;
    std::filesystem::create_directories(absBinFolderPath);
    std::cout << "Created output folder: \"" << absBinFolderPath.string() << "\"" << std::endl;

    OutputResourceFile resFile(m_paths.resourceFile);
    std::vector<TocRecord> toc;
    size_t maxBinFileSize = 0;
    size_t totalBinFilesSize = 0;
    uint16_t crc = 0;
    for (auto &record : db.records)
    {
        const auto fileName = record.makeFileName();
        const auto binFilePathName = absBinFolderPath / fileName;

        const auto fileSize = createGameRecordFile(binFilePathName, record);
        if (fileSize > maxBinFileSize)
            maxBinFileSize = fileSize;
        totalBinFilesSize += fileSize;

        crc += computeFileCRC16(binFilePathName);
        resFile.writeRecord(record.makeResourceName(), m_paths.resourceBinSubFolder / fileName);
        auto tocRecords = record.makeTocRecords();
        toc.insert(toc.end(), tocRecords.begin(), tocRecords.end());
    }

    // Sort TOC alphabetically
    std::ranges::sort(toc, [](const TocRecord& elem1, const TocRecord& elem2) { return elem1.title < elem2.title; });

    const auto titlesFileSize = createTitlesFile(m_paths.titlesFile, toc);
    crc += computeFileCRC16(m_paths.titlesFile);
    resFile.writeRecord(m_paths.titlesFile.filename().stem().string(), m_paths.titlesFile.filename());
    const auto lut = makeChecksumLut(toc);

    size_t numOfCheats = 0;
    std::ranges::for_each(db.records,
    [&numOfCheats](const GameRecord& record) { numOfCheats += record.numberOfCheats(); });

    // Write source file with TOC
    createSourceFile(m_paths.sourceFile, m_paths.includeFile, m_paths.resourceFile, toc, lut);
    const auto sVersion = std::format("{}:{:04x}", db.sVersion, crc);
    createIncludeFile(m_paths.includeFile, toc.size(), lut.size(), numOfCheats, sVersion);

    std::cout << "Version string: " << sVersion << std::endl;
    std::cout << "Total games: " << db.records.size() << std::endl;
    std::cout << "Total cheats: " << numOfCheats << std::endl;
    std::cout << "Uncompressed databaste size: " << totalBinFilesSize << " Bytes" << std::endl;
    std::cout << "Database record max size: " << maxBinFileSize << " Bytes" << std::endl;
    std::cout << "Titles file size: " << titlesFileSize << " Bytes" << std::endl;
}

void DatabaseCreator::createSourceFile(const std::filesystem::path &filepath, const std::filesystem::path &includeFile,
                                       const std::filesystem::path &resourceFile, const std::vector<TocRecord> &toc,
                                       const std::vector<ChecksumLutRecord> &lut)
{
    OutputSourceFile file(filepath);
    file.writeLine("#include <types.h>");
    file.writeLine(std::format("#include \"{}\"", resourceFile.filename().replace_extension(".h").string()));
    file.writeLine(std::format("#include \"{}\"", includeFile.filename().string()));
    file.writeLine("");
    file.writeLine(
        std::format("const struct {} {}[{}] = {{", TocRecord::name(), includeFile.stem().string(), toc.size()));

    for (const auto &record : toc)
        record.write(file);
    file.writeLine("};");
    file.writeLine("");

    file.writeLine(std::format("const struct {} {}_lut[{}] = {{", ChecksumLutRecord::name(),
                               includeFile.stem().string(), lut.size()));
    for (const auto &record : lut)
        record.write(file);
    file.writeLine("};");
}

size_t DatabaseCreator::createTitlesFile(const std::filesystem::path &path, const std::vector<TocRecord> &toc)
{
    OutputBinaryFile file(path);
    file.writeWord(0); // Reserve 2 bytes for file size
    for (auto &record : toc)
        file.writeString(record.gameTitle);
    const auto fileSize = file.size();
    file.rewind();
    file.writeWord(fileSize);
    return fileSize;
}

size_t DatabaseCreator::createGameRecordFile(const std::filesystem::path &filepath, const GameRecord &record)
{
    OutputBinaryFile file(filepath);
    record.writeGameRecord(file);
    return file.size();
}

uint16_t DatabaseCreator::computeFileCRC16(const std::filesystem::path &filepath)
{
    InputBinaryFile file(filepath);
    return file.computeCRC16();
}

void DatabaseCreator::createIncludeFile(const std::filesystem::path &filepath, size_t tocSize, size_t lutSize,
                                        size_t numCheats, std::string_view svVersion)
{
    OutputHeaderFile incFile(filepath);

    incFile.writeLine(std::format("#define DATABASE_VERSION \"{}\"", svVersion));
    incFile.writeLine(std::format("#define NUM_OF_CHEATS {}", numCheats));
    incFile.writeLine(std::format("#define NUM_OF_GAMES {}", tocSize));
    incFile.writeLine("");

    TocRecord::writeDeclaration(incFile);
    incFile.writeLine("");
    ChecksumLutRecord::writeDeclaration(incFile);
    incFile.writeLine("");
    incFile.writeLine(
        std::format("extern const struct {} {}[{}];", TocRecord::name(), filepath.stem().string(), tocSize));
    incFile.writeLine(std::format("extern const struct {} {}_lut[{}];", ChecksumLutRecord::name(),
                                  filepath.stem().string(), lutSize));
}

int DatabaseCreator::generate() const
{
    RomFilesSet romFiles(m_paths.romsFolder, m_paths.cacheFile);

    auto db = loadCodeDatabase(romFiles);
    if (db.records.empty())
        return ERR_FILE_EMPTY;

    createOutputFiles(db);
    romFiles.saveRomContextCache();
    return SUCCESS;
}

int convert(std::string_view svInput)
{
    if (svInput.find(':') != std::string::npos)
    {
        auto binCode = BinaryCode(svInput);
        TextualCode textCode(binCode);
        printNotice(std::format("{} = {}", binCode.toString(), textCode.toString()));
    }
    else if (svInput.find('-') != std::string::npos)
    {
        auto textCode = TextualCode(svInput);
        BinaryCode binCode(textCode);
        printNotice(std::format("{} = {}", textCode.toString(), binCode.toString()));
    }
    else
    {
        printError(std::format("Syntax error: {}", svInput));
        return ERR_INVALID_ARGS;
    }
    return SUCCESS;
}

int execute(std::deque<std::string> &cmdArgs)
{
    if (cmdArgs.front() == "--convert")
    {
        cmdArgs.pop_front();
        return convert(cmdArgs.front());
    }

    if (cmdArgs.front() == "--generate")
    {
        InputParameters params;

        std::unordered_map<std::string_view, std::string &> nameToParams{ { "-P", params.projectFolder },
            { "-R", params.romsFolder },
            { "-d", params.inputFile },
            { "-c", params.cacheFile },
            { "-N", params.name } };

        cmdArgs.pop_front();
        while (!cmdArgs.empty())
        {
            auto it = nameToParams.find(cmdArgs.front());
            if (it == nameToParams.end())
            {
                printError(std::format("Unknown command line argument \"{}\"", cmdArgs.front()));
                return ERR_INVALID_ARGS;
            }
            if (!it->second.empty())
            {
                printError(std::format("Parameter {} is already set to {}", it->first, it->second));
                return ERR_INVALID_ARGS;
            }
            cmdArgs.pop_front();
            if (cmdArgs.empty())
            {
                printError(std::format("Parameter expected after {}", it->first));
                return ERR_INVALID_ARGS;
            }
            it->second = cmdArgs.front();
            cmdArgs.pop_front();
        }

        DatabaseCreator dbCreator(params);
        return dbCreator.generate();
    }

    std::cout << "Invalid command line arguments" << std::endl;
    return ERR_INVALID_ARGS;
}

int main(int argc, char *argv[])
{
    std::deque<std::string> cmdArgs;

    for (int i = 1; i < argc; i++)
        cmdArgs.emplace_back(argv[i]);

    if (cmdArgs.size() < 2)
    {
        std::cout << "GenieTool " << PROGRAM_VERSION << std::endl << std::endl;
        std::cout << "Create database files for GenieCommander:" << std::endl;
        std::cout << PROGRAM_FILE
                  << " [--nocolors] --generate -d <input database file> -R <ROMs base folder> "
                  "-P <project base folder> [-c <cache file>] [-N <database name>]"
                  << std::endl
                  << std::endl;
        std::cout << "Encrypt/decrypt GameGenie code:" << std::endl;
        std::cout << PROGRAM_FILE << " [--nocolors] --convert <address:value>/<XXXX-XXXX>" << std::endl;
        return ERR_INVALID_ARGS;
    }

    if (cmdArgs.front() == "--nocolors")
    {
        gbUseColors = false;
        cmdArgs.pop_front();
    }
    else
    {
#ifdef _WIN32
        // Enable console color sequences
        HANDLE hConsole = ::GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD dwMode = 0;
        ::GetConsoleMode(hConsole, &dwMode);
        ::SetConsoleMode(hConsole, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
    }

    try
    {
        return execute(cmdArgs);
    }
    catch (std::invalid_argument &ex)
    {
        printError(ex.what());
        return ERR_INVALID_ARGS;
    }
    catch (std::exception &ex)
    {
        printError(ex.what());
        return ERR_EXCEPTION;
    }
    catch (...)
    {
        printError("Unknown exception!");
        return ERR_EXCEPTION;
    }
}
