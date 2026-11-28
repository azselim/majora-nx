// SPDX-License-Identifier: GPL-2.0-or-later
#include "qtcompat.h"

#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstring>
#include <ctime>
#include <random>
#include <regex>
#include <thread>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace {

constexpr char HexDigits[] = "0123456789abcdef";
constexpr char Base64Digits[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string_view Trim(std::string_view s) {
    while (!s.empty() && QChar(s.front()).isSpace()) {
        s.remove_prefix(1);
    }
    while (!s.empty() && QChar(s.back()).isSpace()) {
        s.remove_suffix(1);
    }
    return s;
}

char Lower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

bool EqualAt(std::string_view hay, std::size_t at, std::string_view needle,
             Qt::CaseSensitivity cs) {
    if (at + needle.size() > hay.size()) {
        return false;
    }
    if (cs == Qt::CaseSensitive) {
        return hay.compare(at, needle.size(), needle) == 0;
    }
    for (std::size_t i = 0; i < needle.size(); ++i) {
        if (Lower(hay[at + i]) != Lower(needle[i])) {
            return false;
        }
    }
    return true;
}

template <class T>
T ParseInteger(std::string_view text, bool* ok, int base) {
    auto s = Trim(text);
    bool negative = false;
    if (!s.empty() && (s.front() == '+' || s.front() == '-')) {
        negative = s.front() == '-';
        s.remove_prefix(1);
    }
    if (base == 0) {
        if (s.starts_with("0x") || s.starts_with("0X")) {
            base = 16;
            s.remove_prefix(2);
        } else if (s.size() > 1 && s.front() == '0') {
            base = 8;
            s.remove_prefix(1);
        } else {
            base = 10;
        }
    } else if (base == 16 && (s.starts_with("0x") || s.starts_with("0X"))) {
        s.remove_prefix(2);
    }
    unsigned long long magnitude = 0;
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), magnitude, base);
    bool good = !s.empty() && error == std::errc{} && end == s.data() + s.size();
    T result{};
    if (good) {
        if constexpr (std::is_signed_v<T>) {
            const auto limit = static_cast<unsigned long long>(std::numeric_limits<T>::max());
            if (magnitude > limit + (negative ? 1 : 0)) {
                good = false;
            } else {
                result = negative ? static_cast<T>(0 - magnitude) : static_cast<T>(magnitude);
            }
        } else {
            if (negative || magnitude > std::numeric_limits<T>::max()) {
                good = false;
            } else {
                result = static_cast<T>(magnitude);
            }
        }
    }
    if (ok) {
        *ok = good;
    }
    return good ? result : T{};
}

double ParseDouble(std::string_view text, bool* ok) {
    const std::string s{Trim(text)};
    char* end = nullptr;
    errno = 0;
    const double v = s.empty() ? 0.0 : std::strtod(s.c_str(), &end);
    const bool good = !s.empty() && end == s.c_str() + s.size() && errno != ERANGE &&
                      std::isfinite(v);
    if (ok) {
        *ok = good;
    }
    return good ? v : 0.0;
}

std::string FormatInteger(unsigned long long magnitude, bool negative, int base) {
    if (base < 2 || base > 36) {
        base = 10;
    }
    char buffer[72];
    const auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), magnitude, base);
    std::string digits(buffer, end);
    return negative ? "-" + digits : digits;
}

nlohmann::json NormalizeNumbers(const nlohmann::json& j) {
    // QJsonDocument writes whole doubles without a fraction.
    if (j.is_number_float()) {
        const double d = j.get<double>();
        if (std::isfinite(d) && std::floor(d) == d && std::abs(d) < 9007199254740992.0) {
            return static_cast<std::int64_t>(d);
        }
        return j;
    }
    if (j.is_array()) {
        auto out = nlohmann::json::array();
        for (const auto& v : j) {
            out.push_back(NormalizeNumbers(v));
        }
        return out;
    }
    if (j.is_object()) {
        auto out = nlohmann::json::object();
        for (auto it = j.begin(); it != j.end(); ++it) {
            out[it.key()] = NormalizeNumbers(it.value());
        }
        return out;
    }
    return j;
}

bool StatPath(const QString& path, struct stat& st) {
    return !path.isEmpty() && ::stat(path.c_str(), &st) == 0;
}

bool LstatPath(const QString& path, struct stat& st) {
#ifdef __SWITCH__
    // FAT/exFAT have no symlinks, and libnx's devoptab has no lstat.
    return StatPath(path, st);
#else
    return !path.isEmpty() && ::lstat(path.c_str(), &st) == 0;
#endif
}

bool AccessPath(const QString& path, int mode) {
#ifdef __SWITCH__
    // Horizon has no per-user permissions; anything stat can see is usable.
    (void)mode;
    struct stat st {};
    return StatPath(path, st);
#else
    return !path.isEmpty() && ::access(path.c_str(), mode) == 0;
#endif
}

bool IsDirectoryPath(const QString& path) {
    struct stat st {};
    return StatPath(path, st) && S_ISDIR(st.st_mode);
}

bool MakeDirectory(const QString& path) {
    if (IsDirectoryPath(path)) {
        return true;
    }
    return ::mkdir(path.c_str(), 0755) == 0 || IsDirectoryPath(path);
}

bool RemoveTree(const QString& path) {
    struct stat st {};
    if (!LstatPath(path, st)) {
        return errno == ENOENT;
    }
    if (!S_ISDIR(st.st_mode)) {
        return ::unlink(path.c_str()) == 0;
    }
    bool ok = true;
    if (DIR* dir = ::opendir(path.c_str())) {
        while (const dirent* entry = ::readdir(dir)) {
            const std::string_view name{entry->d_name};
            if (name == "." || name == "..") {
                continue;
            }
            ok &= RemoveTree(path + "/" + QString(entry->d_name));
        }
        ::closedir(dir);
    }
    return ::rmdir(path.c_str()) == 0 && ok;
}

std::vector<std::string> ListDirectory(const QString& path) {
    std::vector<std::string> names;
    if (DIR* dir = ::opendir(path.c_str())) {
        while (const dirent* entry = ::readdir(dir)) {
            const std::string_view name{entry->d_name};
            if (name != "." && name != "..") {
                names.emplace_back(name);
            }
        }
        ::closedir(dir);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool Wildcard(std::string_view pattern, std::string_view name) {
    std::size_t p = 0, n = 0, star = std::string_view::npos, mark = 0;
    while (n < name.size()) {
        if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == name[n])) {
            ++p;
            ++n;
        } else if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            mark = n;
        } else if (star != std::string_view::npos) {
            p = star + 1;
            n = ++mark;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*') {
        ++p;
    }
    return p == pattern.size();
}

bool AcceptEntry(const QString& full_path, const std::string& name, const QStringList& filters,
                 QDir::Filters flags) {
    if (flags == QDir::NoFilter) {
        flags = QDir::AllEntries;
    }
    struct stat st {};
    if (!StatPath(full_path, st)) {
        return false;
    }
    const bool is_dir = S_ISDIR(st.st_mode);
    if ((flags & QDir::NoSymLinks)) {
        struct stat lst {};
        if (LstatPath(full_path, lst) && S_ISLNK(lst.st_mode)) {
            return false;
        }
    }
    if (!(flags & QDir::Hidden) && !name.empty() && name.front() == '.') {
        return false;
    }
    if (is_dir) {
        if (!(flags & (QDir::Dirs | QDir::AllDirs))) {
            return false;
        }
        if (!(flags & QDir::AllDirs) && !filters.empty() &&
            !QDir::match(filters, QString::fromStdString(name))) {
            return false;
        }
        return true;
    }
    if (!(flags & QDir::Files)) {
        return false;
    }
    return filters.empty() || QDir::match(filters, QString::fromStdString(name));
}

std::string FormatTime(const std::string& format, std::int64_t msecs, bool utc) {
    const std::time_t seconds = static_cast<std::time_t>(msecs / 1000);
    std::tm tm{};
    if (utc) {
        gmtime_r(&seconds, &tm);
    } else {
        localtime_r(&seconds, &tm);
    }
    const int millis = static_cast<int>(((msecs % 1000) + 1000) % 1000);
    std::string out;
    const auto pad = [&](int v, int width) {
        std::string s = std::to_string(v);
        if (static_cast<int>(s.size()) < width) {
            s.insert(0, static_cast<std::size_t>(width) - s.size(), '0');
        }
        out += s;
    };
    for (std::size_t i = 0; i < format.size();) {
        const auto run = [&](char c) {
            std::size_t n = 0;
            while (i + n < format.size() && format[i + n] == c) {
                ++n;
            }
            return n;
        };
        const char c = format[i];
        std::size_t n = 0;
        switch (c) {
        case 'y':
            n = run('y');
            if (n >= 4) {
                pad(tm.tm_year + 1900, 4);
                n = 4;
            } else {
                pad((tm.tm_year + 1900) % 100, 2);
                n = 2;
            }
            break;
        case 'M':
            n = std::min<std::size_t>(run('M'), 2);
            pad(tm.tm_mon + 1, static_cast<int>(n));
            break;
        case 'd':
            n = std::min<std::size_t>(run('d'), 2);
            pad(tm.tm_mday, static_cast<int>(n));
            break;
        case 'H':
        case 'h':
            n = std::min<std::size_t>(run(c), 2);
            pad(tm.tm_hour, static_cast<int>(n));
            break;
        case 'm':
            n = std::min<std::size_t>(run('m'), 2);
            pad(tm.tm_min, static_cast<int>(n));
            break;
        case 's':
            n = std::min<std::size_t>(run('s'), 2);
            pad(tm.tm_sec, static_cast<int>(n));
            break;
        case 'z':
            n = run('z');
            pad(millis, 3);
            break;
        default:
            out += c;
            n = 1;
            break;
        }
        i += n;
    }
    return out;
}

// FIPS 180-4 SHA-256.
struct Sha256State {
    std::array<std::uint32_t, 8> h{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<std::uint8_t, 64> block{};
    std::size_t used{};
    std::uint64_t total{};

    static std::uint32_t Rotr(std::uint32_t x, int n) {
        return (x >> n) | (x << (32 - n));
    }

    void Compress(const std::uint8_t* p) {
        static constexpr std::uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
            0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
            0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
            0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
            0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
            0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
            0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
            0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
            0xc67178f2};
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (std::uint32_t{p[i * 4]} << 24) | (std::uint32_t{p[i * 4 + 1]} << 16) |
                   (std::uint32_t{p[i * 4 + 2]} << 8) | std::uint32_t{p[i * 4 + 3]};
        }
        for (int i = 16; i < 64; ++i) {
            const auto s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const auto s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        auto a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const auto s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
            const auto ch = (e & f) ^ (~e & g);
            const auto t1 = hh + s1 + ch + k[i] + w[i];
            const auto s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
            const auto maj = (a & b) ^ (a & c) ^ (b & c);
            const auto t2 = s0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }

    void Update(const std::uint8_t* data, std::size_t size) {
        total += size;
        while (size > 0) {
            const std::size_t take = std::min(size, block.size() - used);
            std::memcpy(block.data() + used, data, take);
            used += take;
            data += take;
            size -= take;
            if (used == block.size()) {
                Compress(block.data());
                used = 0;
            }
        }
    }

    std::array<std::uint8_t, 32> Final() const {
        Sha256State copy = *this;
        const std::uint64_t bits = total * 8;
        const std::uint8_t pad = 0x80;
        copy.Update(&pad, 1);
        const std::uint8_t zero = 0;
        while (copy.used != 56) {
            copy.Update(&zero, 1);
        }
        std::uint8_t length[8];
        for (int i = 0; i < 8; ++i) {
            length[i] = static_cast<std::uint8_t>(bits >> (56 - i * 8));
        }
        copy.Update(length, 8);
        std::array<std::uint8_t, 32> out{};
        for (int i = 0; i < 8; ++i) {
            for (int j = 0; j < 4; ++j) {
                out[i * 4 + j] = static_cast<std::uint8_t>(copy.h[i] >> (24 - j * 8));
            }
        }
        return out;
    }
};

std::mt19937_64& Random() {
    thread_local std::mt19937_64 engine{[] {
        std::random_device device;
        const auto now = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        return (static_cast<std::uint64_t>(device()) << 32) ^ device() ^ now;
    }()};
    return engine;
}

} // namespace

// QByteArray

QByteArray QByteArray::fromHex(const QByteArray& hex) {
    QByteArray out;
    int high = -1;
    for (const char c : hex) {
        int v = -1;
        if (c >= '0' && c <= '9') {
            v = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            v = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            v = c - 'A' + 10;
        }
        if (v < 0) {
            continue;
        }
        if (high < 0) {
            high = v;
        } else {
            out.append(static_cast<char>((high << 4) | v));
            high = -1;
        }
    }
    return out;
}

QByteArray QByteArray::toHex() const {
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const unsigned char c : bytes) {
        out += HexDigits[c >> 4];
        out += HexDigits[c & 15];
    }
    return QByteArray{std::move(out)};
}

QByteArray QByteArray::toBase64() const {
    std::string out;
    std::size_t i = 0;
    const auto byte = [&](std::size_t at) {
        return static_cast<unsigned char>(bytes[at]);
    };
    for (; i + 2 < bytes.size(); i += 3) {
        const unsigned v = (byte(i) << 16) | (byte(i + 1) << 8) | byte(i + 2);
        out += Base64Digits[(v >> 18) & 63];
        out += Base64Digits[(v >> 12) & 63];
        out += Base64Digits[(v >> 6) & 63];
        out += Base64Digits[v & 63];
    }
    if (i < bytes.size()) {
        unsigned v = byte(i) << 16;
        if (i + 1 < bytes.size()) {
            v |= byte(i + 1) << 8;
        }
        out += Base64Digits[(v >> 18) & 63];
        out += Base64Digits[(v >> 12) & 63];
        out += i + 1 < bytes.size() ? Base64Digits[(v >> 6) & 63] : '=';
        out += '=';
    }
    return QByteArray{std::move(out)};
}

QByteArray QByteArray::fromBase64(const QByteArray& base64) {
    std::string out;
    unsigned accumulator = 0;
    int bits = 0;
    for (const char c : base64) {
        const char* at = std::strchr(Base64Digits, c);
        if (c == '\0' || !at) {
            continue;
        }
        accumulator = (accumulator << 6) | static_cast<unsigned>(at - Base64Digits);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += static_cast<char>((accumulator >> bits) & 0xff);
        }
    }
    return QByteArray{std::move(out)};
}

QByteArray QByteArray::mid(qsizetype pos, qsizetype len) const {
    if (pos < 0) {
        if (len >= 0) {
            len += pos;
        }
        pos = 0;
    }
    if (pos >= size() || len == 0) {
        return {};
    }
    const std::size_t n = len < 0 ? std::string::npos : static_cast<std::size_t>(std::max<qsizetype>(0, len));
    return QByteArray{bytes.substr(static_cast<std::size_t>(pos), n)};
}

QByteArray QByteArray::trimmed() const {
    return QByteArray{std::string{Trim(bytes)}};
}

qsizetype QByteArray::indexOf(const QByteArray& s, qsizetype from) const {
    const auto at = bytes.find(s.bytes, static_cast<std::size_t>(std::max<qsizetype>(0, from)));
    return at == std::string::npos ? -1 : static_cast<qsizetype>(at);
}

qsizetype QByteArray::indexOf(char c, qsizetype from) const {
    const auto at = bytes.find(c, static_cast<std::size_t>(std::max<qsizetype>(0, from)));
    return at == std::string::npos ? -1 : static_cast<qsizetype>(at);
}

QList<QByteArray> QByteArray::split(char sep) const {
    std::vector<QByteArray> parts;
    std::size_t start = 0;
    while (true) {
        const auto at = bytes.find(sep, start);
        parts.emplace_back(bytes.substr(start, at == std::string::npos ? std::string::npos
                                                                       : at - start));
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    return parts;
}

int QByteArray::toInt(bool* ok, int base) const {
    return ParseInteger<int>(bytes, ok, base);
}

double QByteArray::toDouble(bool* ok) const {
    return ParseDouble(bytes, ok);
}

// QString

void QString::Append(QChar c) {
    const char32_t u = c.unicode();
    if (u < 0x80) {
        text += static_cast<char>(u);
    } else if (u < 0x800) {
        text += static_cast<char>(0xc0 | (u >> 6));
        text += static_cast<char>(0x80 | (u & 0x3f));
    } else if (u < 0x10000) {
        text += static_cast<char>(0xe0 | (u >> 12));
        text += static_cast<char>(0x80 | ((u >> 6) & 0x3f));
        text += static_cast<char>(0x80 | (u & 0x3f));
    } else {
        text += static_cast<char>(0xf0 | (u >> 18));
        text += static_cast<char>(0x80 | ((u >> 12) & 0x3f));
        text += static_cast<char>(0x80 | ((u >> 6) & 0x3f));
        text += static_cast<char>(0x80 | (u & 0x3f));
    }
}

QString QString::fromLatin1(const char* s, qsizetype n) {
    QString r;
    if (!s) {
        return r;
    }
    const std::size_t length = n < 0 ? std::strlen(s) : static_cast<std::size_t>(n);
    for (std::size_t i = 0; i < length; ++i) {
        r.Append(QChar(static_cast<char32_t>(static_cast<unsigned char>(s[i]))));
    }
    return r;
}

QByteArray QString::toLatin1() const {
    std::string out;
    for (std::size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        char32_t u = c;
        std::size_t n = 1;
        if (c >= 0xc0 && c < 0xe0 && i + 1 < text.size()) {
            u = ((c & 0x1f) << 6) | (text[i + 1] & 0x3f);
            n = 2;
        } else if (c >= 0xe0 && c < 0xf0) {
            n = 3;
            u = '?';
        } else if (c >= 0xf0) {
            n = 4;
            u = '?';
        }
        out += u < 0x100 ? static_cast<char>(u) : '?';
        i += n;
    }
    return QByteArray{std::move(out)};
}

QString QString::number(long long n, int base) {
    const bool negative = n < 0;
    const auto magnitude =
        negative ? 0ULL - static_cast<unsigned long long>(n) : static_cast<unsigned long long>(n);
    return FromStd(FormatInteger(magnitude, negative, base));
}

QString QString::number(unsigned long long n, int base) {
    return FromStd(FormatInteger(n, false, base));
}

QString QString::number(double n, char format, int precision) {
    if (std::isnan(n)) {
        return "nan";
    }
    if (std::isinf(n)) {
        return n < 0 ? "-inf" : "inf";
    }
    char spec[8] = {'%', '.', '*', 'g', 0};
    switch (format) {
    case 'f':
    case 'F':
    case 'e':
    case 'E':
    case 'g':
    case 'G':
        spec[3] = format;
        break;
    default:
        break;
    }
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), spec, precision < 0 ? 6 : precision, n);
    return QString(buffer);
}

QString QString::arg(const QString& a, int field_width, QChar fill) const {
    int lowest = 100;
    for (std::size_t i = 0; i + 1 < text.size(); ++i) {
        if (text[i] != '%' || !QChar(text[i + 1]).isDigit()) {
            continue;
        }
        int v = text[i + 1] - '0';
        if (i + 2 < text.size() && QChar(text[i + 2]).isDigit()) {
            v = v * 10 + (text[i + 2] - '0');
        }
        if (v > 0) {
            lowest = std::min(lowest, v);
        }
    }
    if (lowest == 100) {
        return *this;
    }
    QString value = a;
    const qsizetype width = std::abs(field_width);
    if (value.size() < width) {
        const QString padding(width - value.size(), fill);
        value = field_width > 0 ? padding + value : value + padding;
    }
    std::string out;
    for (std::size_t i = 0; i < text.size();) {
        if (text[i] == '%' && i + 1 < text.size() && QChar(text[i + 1]).isDigit()) {
            int v = text[i + 1] - '0';
            std::size_t n = 2;
            if (i + 2 < text.size() && QChar(text[i + 2]).isDigit()) {
                const int two = v * 10 + (text[i + 2] - '0');
                if (two == lowest) {
                    v = two;
                    n = 3;
                }
            }
            if (v == lowest) {
                out += value.text;
                i += n;
                continue;
            }
        }
        out += text[i++];
    }
    return FromStd(out);
}

bool QString::startsWith(const QString& s, Qt::CaseSensitivity cs) const {
    return EqualAt(text, 0, s.text, cs);
}

bool QString::endsWith(const QString& s, Qt::CaseSensitivity cs) const {
    return s.text.size() <= text.size() && EqualAt(text, text.size() - s.text.size(), s.text, cs);
}

qsizetype QString::indexOf(const QString& s, qsizetype from, Qt::CaseSensitivity cs) const {
    if (from < 0) {
        from = std::max<qsizetype>(0, size() + from);
    }
    for (std::size_t i = static_cast<std::size_t>(from); i + s.text.size() <= text.size(); ++i) {
        if (EqualAt(text, i, s.text, cs)) {
            return static_cast<qsizetype>(i);
        }
    }
    return -1;
}

qsizetype QString::lastIndexOf(const QString& s, qsizetype from, Qt::CaseSensitivity cs) const {
    if (s.text.size() > text.size()) {
        return -1;
    }
    qsizetype start = static_cast<qsizetype>(text.size() - s.text.size());
    if (from >= 0) {
        start = std::min(start, from);
    } else if (from < -1) {
        start = std::min(start, size() + from);
    }
    for (qsizetype i = start; i >= 0; --i) {
        if (EqualAt(text, static_cast<std::size_t>(i), s.text, cs)) {
            return i;
        }
    }
    return -1;
}

qsizetype QString::count(const QString& s) const {
    if (s.isEmpty()) {
        return size() + 1;
    }
    qsizetype n = 0;
    for (auto at = text.find(s.text); at != std::string::npos; at = text.find(s.text, at + 1)) {
        ++n;
    }
    return n;
}

int QString::compare(const QString& other, Qt::CaseSensitivity cs) const {
    if (cs == Qt::CaseSensitive) {
        const int c = text.compare(other.text);
        return c < 0 ? -1 : c > 0 ? 1 : 0;
    }
    return toLower().compare(other.toLower(), Qt::CaseSensitive);
}

QString QString::mid(qsizetype pos, qsizetype n) const {
    if (pos < 0) {
        if (n >= 0) {
            n += pos;
        }
        pos = 0;
    }
    if (pos >= size() || n == 0) {
        return {};
    }
    return FromStd(text.substr(static_cast<std::size_t>(pos),
                               n < 0 ? std::string::npos
                                     : static_cast<std::size_t>(std::max<qsizetype>(0, n))));
}

QString QString::trimmed() const {
    return FromStd(std::string{Trim(text)});
}

QString QString::simplified() const {
    std::string out;
    bool space = false;
    for (const char c : Trim(text)) {
        if (QChar(c).isSpace()) {
            space = true;
            continue;
        }
        if (space) {
            out += ' ';
            space = false;
        }
        out += c;
    }
    return FromStd(out);
}

QString QString::toLower() const {
    std::string out = text;
    for (char& c : out) {
        c = Lower(c);
    }
    return FromStd(out);
}

QString QString::toUpper() const {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 32);
        }
    }
    return FromStd(out);
}

QString QString::repeated(qsizetype times) const {
    std::string out;
    for (qsizetype i = 0; i < times; ++i) {
        out += text;
    }
    return FromStd(out);
}

QString QString::leftJustified(qsizetype width, QChar fill, bool truncate) const {
    if (size() >= width) {
        return truncate ? left(width) : *this;
    }
    return *this + QString(width - size(), fill);
}

QString QString::rightJustified(qsizetype width, QChar fill, bool truncate) const {
    if (size() >= width) {
        return truncate ? left(width) : *this;
    }
    return QString(width - size(), fill) + *this;
}

QString QString::section(const QString& sep, qsizetype start, qsizetype end) const {
    const auto parts = split(sep);
    const qsizetype count = parts.size();
    if (start < 0) {
        start += count;
    }
    if (end < 0) {
        end += count;
    }
    start = std::max<qsizetype>(0, start);
    end = std::min<qsizetype>(count - 1, end);
    if (start > end || start >= count) {
        return {};
    }
    QStringList selected;
    for (qsizetype i = start; i <= end; ++i) {
        selected.push_back(parts.at(i));
    }
    return selected.join(sep);
}

QStringList QString::split(const QString& sep, Qt::SplitBehavior behavior,
                           Qt::CaseSensitivity cs) const {
    QStringList parts;
    if (sep.isEmpty()) {
        if (behavior == Qt::KeepEmptyParts) {
            parts.push_back({});
        }
        for (const char c : text) {
            parts.push_back(QString(&c, 1));
        }
        if (behavior == Qt::KeepEmptyParts) {
            parts.push_back({});
        }
        return parts;
    }
    qsizetype start = 0;
    while (true) {
        const auto at = indexOf(sep, start, cs);
        const auto part = mid(start, at < 0 ? -1 : at - start);
        if (behavior == Qt::KeepEmptyParts || !part.isEmpty()) {
            parts.push_back(part);
        }
        if (at < 0) {
            break;
        }
        start = at + sep.size();
    }
    return parts;
}

QStringList QString::split(QChar sep, Qt::SplitBehavior behavior, Qt::CaseSensitivity cs) const {
    return split(QString(sep), behavior, cs);
}

QString& QString::replace(const QString& before, const QString& after, Qt::CaseSensitivity cs) {
    if (before.isEmpty()) {
        return *this;
    }
    std::string out;
    std::size_t i = 0;
    while (i < text.size()) {
        if (EqualAt(text, i, before.text, cs)) {
            out += after.text;
            i += before.text.size();
        } else {
            out += text[i++];
        }
    }
    text = std::move(out);
    return *this;
}

int QString::toInt(bool* ok, int base) const {
    return ParseInteger<int>(text, ok, base);
}

unsigned QString::toUInt(bool* ok, int base) const {
    return ParseInteger<unsigned>(text, ok, base);
}

qint64 QString::toLongLong(bool* ok, int base) const {
    return ParseInteger<qint64>(text, ok, base);
}

quint64 QString::toULongLong(bool* ok, int base) const {
    return ParseInteger<quint64>(text, ok, base);
}

double QString::toDouble(bool* ok) const {
    return ParseDouble(text, ok);
}

QString QStringList::join(const QString& sep) const {
    QString out;
    for (std::size_t i = 0; i < std::vector<QString>::size(); ++i) {
        if (i) {
            out += sep;
        }
        out += (*this)[i];
    }
    return out;
}

bool QStringList::contains(const QString& s, Qt::CaseSensitivity cs) const {
    return std::any_of(begin(), end(), [&](const QString& v) { return v.compare(s, cs) == 0; });
}

// JSON

QJsonValue::QJsonValue(Type type) {
    switch (type) {
    case Bool:
        value = false;
        break;
    case Double:
        value = 0.0;
        break;
    case String:
        value = std::string{};
        break;
    case Array:
        value = nlohmann::json::array();
        break;
    case Object:
        value = nlohmann::json::object();
        break;
    case Undefined:
        undefined = true;
        break;
    case Null:
        break;
    }
}

QJsonValue::Type QJsonValue::type() const {
    if (undefined) {
        return Undefined;
    }
    switch (value.type()) {
    case nlohmann::json::value_t::boolean:
        return Bool;
    case nlohmann::json::value_t::number_integer:
    case nlohmann::json::value_t::number_unsigned:
    case nlohmann::json::value_t::number_float:
        return Double;
    case nlohmann::json::value_t::string:
        return String;
    case nlohmann::json::value_t::array:
        return Array;
    case nlohmann::json::value_t::object:
        return Object;
    default:
        return Null;
    }
}

int QJsonValue::toInt(int fallback) const {
    if (!isDouble()) {
        return fallback;
    }
    const double d = value.get<double>();
    if (std::floor(d) != d || d < std::numeric_limits<int>::min() ||
        d > std::numeric_limits<int>::max()) {
        return fallback;
    }
    return static_cast<int>(d);
}

qint64 QJsonValue::toInteger(qint64 fallback) const {
    if (value.is_number_integer()) {
        return value.get<qint64>();
    }
    if (!isDouble()) {
        return fallback;
    }
    const double d = value.get<double>();
    if (std::floor(d) != d || std::abs(d) > 9007199254740992.0) {
        return fallback;
    }
    return static_cast<qint64>(d);
}

const QJsonValue QJsonValue::operator[](const QString& key) const {
    if (!value.is_object()) {
        return QJsonValue(Undefined);
    }
    const auto it = value.find(key.str());
    return it == value.end() ? QJsonValue(Undefined) : FromJson(*it);
}

const QJsonValue QJsonValue::operator[](qsizetype i) const {
    if (!value.is_array() || i < 0 || i >= static_cast<qsizetype>(value.size())) {
        return QJsonValue(Undefined);
    }
    return FromJson(value[static_cast<std::size_t>(i)]);
}

QStringList QJsonObject::keys() const {
    QStringList out;
    for (auto it = json_.begin(); it != json_.end(); ++it) {
        out.push_back(QString::fromStdString(it.key()));
    }
    return out;
}

QJsonDocument QJsonDocument::fromJson(const QByteArray& json, QJsonParseError* error) {
    QJsonDocument doc;
    auto parsed = nlohmann::json::parse(json.str(), nullptr, false);
    if (parsed.is_discarded() || !(parsed.is_object() || parsed.is_array())) {
        if (error) {
            error->error = QJsonParseError::IllegalValue;
            error->message = "illegal value";
        }
        return doc;
    }
    if (error) {
        error->error = QJsonParseError::NoError;
        error->message = "no error occurred";
    }
    doc.value = std::move(parsed);
    return doc;
}

QByteArray QJsonDocument::toJson(JsonFormat format) const {
    const auto normalized = NormalizeNumbers(value);
    if (format == Compact) {
        return QByteArray{normalized.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)};
    }
    return QByteArray{normalized.dump(4, ' ', false, nlohmann::json::error_handler_t::replace) +
                      "\n"};
}

// QFile

QFile::~QFile() {
    close();
}

void QFile::SetError(FileError code, const QString& what) {
    error_code = code;
    error_string = what + ": " + QString(std::strerror(errno));
}

bool QFile::open(OpenMode m) {
    close();
    unsetError();
    if (name.isEmpty()) {
        error_code = OpenError;
        error_string = "No file name specified";
        return false;
    }
    const bool read = m & ReadOnly;
    const bool write = m & WriteOnly;
    const bool append = m & Append;
    if ((m & NewOnly) && exists()) {
        error_code = OpenError;
        error_string = "File already exists";
        return false;
    }
    if ((m & ExistingOnly) && !exists()) {
        error_code = OpenError;
        error_string = "File does not exist";
        return false;
    }
    const char* fmode = "rb";
    if (append) {
        fmode = read ? "a+b" : "ab";
    } else if (read && write) {
        fmode = (m & Truncate) || !exists() ? "w+b" : "r+b";
    } else if (write) {
        fmode = "wb";
    }
    handle = std::fopen(name.c_str(), fmode);
    if (!handle) {
        SetError(OpenError, "Cannot open " + name);
        return false;
    }
    mode = m | (append ? WriteOnly : 0u);
    return true;
}

void QFile::close() {
    if (handle) {
        std::fclose(handle);
        handle = nullptr;
    }
    mode = NotOpen;
}

bool QFile::flush() {
    return handle && std::fflush(handle) == 0;
}

QByteArray QFile::readAll() {
    if (!handle) {
        return {};
    }
    std::string out;
    char buffer[16384];
    std::size_t n;
    while ((n = std::fread(buffer, 1, sizeof(buffer), handle)) > 0) {
        out.append(buffer, n);
    }
    if (std::ferror(handle)) {
        SetError(ReadError, "Cannot read " + name);
    }
    return QByteArray{std::move(out)};
}

QByteArray QFile::read(qint64 max_size) {
    QByteArray out(static_cast<qsizetype>(std::max<qint64>(0, max_size)), '\0');
    const auto n = read(out.data(), max_size);
    out.resize(n < 0 ? 0 : n);
    return out;
}

qint64 QFile::read(char* data, qint64 max_size) {
    if (!handle || max_size < 0) {
        return -1;
    }
    const std::size_t n = std::fread(data, 1, static_cast<std::size_t>(max_size), handle);
    if (n == 0 && std::ferror(handle)) {
        SetError(ReadError, "Cannot read " + name);
        return -1;
    }
    return static_cast<qint64>(n);
}

QByteArray QFile::readLine(qint64 max_size) {
    if (!handle) {
        return {};
    }
    std::string out;
    int c;
    while ((max_size <= 0 || static_cast<qint64>(out.size()) < max_size - 1) &&
           (c = std::fgetc(handle)) != EOF) {
        out += static_cast<char>(c);
        if (c == '\n') {
            break;
        }
    }
    return QByteArray{std::move(out)};
}

qint64 QFile::write(const char* data, qint64 size) {
    if (!handle || !(mode & WriteOnly) || size < 0) {
        error_code = WriteError;
        error_string = "File not open for writing";
        return -1;
    }
    const std::size_t n = std::fwrite(data, 1, static_cast<std::size_t>(size), handle);
    if (n != static_cast<std::size_t>(size)) {
        SetError(WriteError, "Cannot write " + name);
        return n == 0 ? -1 : static_cast<qint64>(n);
    }
    return size;
}

qint64 QFile::write(const char* data) {
    return write(data, static_cast<qint64>(std::strlen(data)));
}

bool QFile::seek(qint64 position) {
    return handle && std::fseek(handle, static_cast<long>(position), SEEK_SET) == 0;
}

qint64 QFile::pos() const {
    return handle ? static_cast<qint64>(std::ftell(handle)) : 0;
}

bool QFile::atEnd() const {
    if (!handle) {
        return true;
    }
    return pos() >= size();
}

qint64 QFile::size() const {
    if (handle) {
        std::fflush(handle);
        struct stat st {};
        if (::fstat(fileno(handle), &st) == 0) {
            return static_cast<qint64>(st.st_size);
        }
    }
    struct stat st {};
    return StatPath(name, st) ? static_cast<qint64>(st.st_size) : 0;
}

bool QFile::resize(qint64 new_size) {
    if (handle) {
        std::fflush(handle);
        return ::ftruncate(fileno(handle), static_cast<off_t>(new_size)) == 0;
    }
    return ::truncate(name.c_str(), static_cast<off_t>(new_size)) == 0;
}

bool QFile::remove() {
    close();
    if (!remove(name)) {
        SetError(RemoveError, "Cannot remove " + name);
        return false;
    }
    return true;
}

bool QFile::rename(const QString& new_name) {
    close();
    if (!rename(name, new_name)) {
        SetError(RenameError, "Cannot rename " + name);
        return false;
    }
    name = new_name;
    return true;
}

bool QFile::exists(const QString& name) {
    struct stat st {};
    return StatPath(name, st);
}

bool QFile::remove(const QString& name) {
    return !name.isEmpty() && ::unlink(name.c_str()) == 0;
}

bool QFile::rename(const QString& old_name, const QString& new_name) {
    // Like Qt, refuse to replace an existing destination.
    if (old_name.isEmpty() || new_name.isEmpty() || exists(new_name)) {
        return false;
    }
    return std::rename(old_name.c_str(), new_name.c_str()) == 0;
}

bool QFile::copy(const QString& old_name, const QString& new_name) {
    if (exists(new_name)) {
        return false;
    }
    QFile in(old_name);
    if (!in.open(ReadOnly)) {
        return false;
    }
    QFile out(new_name);
    if (!out.open(WriteOnly)) {
        return false;
    }
    char buffer[65536];
    qint64 n;
    while ((n = in.read(buffer, sizeof(buffer))) > 0) {
        if (out.write(buffer, n) != n) {
            out.close();
            remove(new_name);
            return false;
        }
    }
    out.close();
    if (n < 0) {
        remove(new_name);
        return false;
    }
    return true;
}

// QSaveFile

QSaveFile::~QSaveFile() {
    if (temp.isOpen()) {
        temp.close();
        QFile::remove(temp_name);
    }
}

bool QSaveFile::open(OpenMode mode) {
    if (!(mode & WriteOnly) || (mode & (ReadOnly | Append))) {
        error_string = "QSaveFile only supports write-only access";
        return false;
    }
    failed = false;
    error_string.clear();
    temp_name = name + ".tmp-" + QString::number(static_cast<unsigned long long>(Random()()), 16);
    temp.setFileName(temp_name);
    if (!temp.open(WriteOnly)) {
        error_string = temp.errorString();
        return false;
    }
    return true;
}

qint64 QSaveFile::write(const char* data) {
    return write(data, static_cast<qint64>(std::strlen(data)));
}

bool QSaveFile::commit() {
    if (!temp.isOpen()) {
        return false;
    }
    const bool flushed = temp.flush();
    temp.close();
    if (failed || !flushed) {
        QFile::remove(temp_name);
        if (error_string.isEmpty()) {
            error_string = "Write failed";
        }
        return false;
    }
    if (std::rename(temp_name.c_str(), name.c_str()) == 0) {
        return true;
    }
    // Horizon's filesystem refuses to rename over an existing file. Move the old file aside
    // first so a failure leaves either the old or the new contents in place.
    const QString backup = name + ".old-" +
                           QString::number(static_cast<unsigned long long>(Random()()), 16);
    const bool had_old = QFile::exists(name);
    if (had_old && std::rename(name.c_str(), backup.c_str()) != 0) {
        error_string = "Cannot replace " + name + ": " + QString(std::strerror(errno));
        QFile::remove(temp_name);
        return false;
    }
    if (std::rename(temp_name.c_str(), name.c_str()) != 0) {
        error_string = "Cannot replace " + name + ": " + QString(std::strerror(errno));
        if (had_old) {
            std::rename(backup.c_str(), name.c_str());
        }
        QFile::remove(temp_name);
        return false;
    }
    if (had_old) {
        QFile::remove(backup);
    }
    return true;
}

// QDir

QString QDir::cleanPath(const QString& input) {
    const std::string path = fromNativeSeparators(input).str();
    if (path.empty()) {
        return {};
    }
    // Keep a device prefix such as "sdmc:" intact.
    std::string prefix;
    std::string rest = path;
    if (const auto colon = path.find(':');
        colon != std::string::npos && path.find('/') > colon) {
        prefix = path.substr(0, colon + 1);
        rest = path.substr(colon + 1);
    }
    const bool absolute = !rest.empty() && rest.front() == '/';
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= rest.size()) {
        const auto at = rest.find('/', start);
        const std::string part =
            rest.substr(start, at == std::string::npos ? std::string::npos : at - start);
        if (part == "..") {
            if (!parts.empty() && parts.back() != "..") {
                parts.pop_back();
            } else if (!absolute) {
                parts.push_back(part);
            }
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    std::string out = prefix + (absolute ? "/" : "");
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) {
            out += '/';
        }
        out += parts[i];
    }
    if (out.empty()) {
        out = ".";
    }
    return QString::fromStdString(out);
}

QString QDir::fromNativeSeparators(const QString& path) {
    QString out = path;
    return out.replace(QChar('\\'), QChar('/'));
}

bool QDir::isAbsolutePath(const QString& path) {
    if (path.startsWith('/')) {
        return true;
    }
    const auto colon = path.indexOf(QChar(':'));
    const auto slash = path.indexOf(QChar('/'));
    return colon > 0 && (slash < 0 || colon < slash);
}

QString QDir::currentPath() {
    char buffer[1024];
    return ::getcwd(buffer, sizeof(buffer)) ? QString(buffer) : QString(".");
}

QString QDir::homePath() {
#ifdef __SWITCH__
    return "sdmc:";
#else
    const char* home = std::getenv("HOME");
    return home ? QString(home) : currentPath();
#endif
}

QString QDir::tempPath() {
#ifdef __SWITCH__
#ifndef DEKOPON_SD_DIR
#define DEKOPON_SD_DIR "dekopon-dekui"
#endif
    return "sdmc:/switch/" DEKOPON_SD_DIR "/temp";
#else
    const char* tmp = std::getenv("TMPDIR");
    return tmp ? cleanPath(tmp) : QString("/tmp");
#endif
}

QString QDir::absolutePath() const {
    if (isAbsolutePath(dir_path)) {
        return cleanPath(dir_path);
    }
    return cleanPath(currentPath() + "/" + dir_path);
}

QString QDir::canonicalPath() const {
    return exists() ? absolutePath() : QString{};
}

QString QDir::dirName() const {
    const auto clean = cleanPath(dir_path);
    const auto at = clean.lastIndexOf(QChar('/'));
    return at < 0 ? clean : clean.mid(at + 1);
}

QString QDir::filePath(const QString& name) const {
    if (isAbsolutePath(name)) {
        return name;
    }
    if (dir_path == "." || dir_path.isEmpty()) {
        return name;
    }
    if (name.isEmpty()) {
        return dir_path;
    }
    return dir_path.endsWith('/') ? dir_path + name : dir_path + "/" + name;
}

QString QDir::absoluteFilePath(const QString& name) const {
    if (isAbsolutePath(name)) {
        return name;
    }
    const auto base = absolutePath();
    return name.isEmpty() ? base : (base.endsWith('/') ? base + name : base + "/" + name);
}

QString QDir::relativeFilePath(const QString& name) const {
    const auto base = cleanPath(absolutePath()).split('/', Qt::SkipEmptyParts);
    const auto target = cleanPath(absoluteFilePath(name)).split('/', Qt::SkipEmptyParts);
    qsizetype common = 0;
    while (common < base.size() && common < target.size() && base.at(common) == target.at(common)) {
        ++common;
    }
    QStringList parts;
    for (qsizetype i = common; i < base.size(); ++i) {
        parts.push_back("..");
    }
    for (qsizetype i = common; i < target.size(); ++i) {
        parts.push_back(target.at(i));
    }
    return parts.isEmpty() ? QString(".") : parts.join('/');
}

bool QDir::exists() const {
    return IsDirectoryPath(dir_path);
}

bool QDir::isReadable() const {
    return AccessPath(dir_path, R_OK);
}

bool QDir::exists(const QString& name) const {
    return QFile::exists(filePath(name));
}

bool QDir::isEmpty() const {
    return ListDirectory(dir_path).empty();
}

bool QDir::mkdir(const QString& name) const {
    const auto path = filePath(name);
    return !IsDirectoryPath(path) && ::mkdir(path.c_str(), 0755) == 0;
}

bool QDir::mkpath(const QString& name) const {
    const auto path = cleanPath(filePath(name));
    if (IsDirectoryPath(path)) {
        return true;
    }
    const auto parent = path.lastIndexOf(QChar('/'));
    if (parent > 0 && !path.mid(0, parent).endsWith(':')) {
        if (!QDir().mkpath(path.mid(0, parent))) {
            return false;
        }
    }
    return MakeDirectory(path);
}

bool QDir::rmdir(const QString& name) const {
    return ::rmdir(filePath(name).c_str()) == 0;
}

bool QDir::rmpath(const QString& name) const {
    QString path = cleanPath(filePath(name));
    bool removed = false;
    while (!path.isEmpty() && path != "." && ::rmdir(path.c_str()) == 0) {
        removed = true;
        const auto at = path.lastIndexOf(QChar('/'));
        if (at <= 0) {
            break;
        }
        path = path.mid(0, at);
    }
    return removed;
}

bool QDir::remove(const QString& name) const {
    return QFile::remove(filePath(name));
}

bool QDir::rename(const QString& old_name, const QString& new_name) const {
    const auto from = filePath(old_name);
    const auto to = filePath(new_name);
    if (from.isEmpty() || to.isEmpty() || QFile::exists(to)) {
        return false;
    }
    return std::rename(from.c_str(), to.c_str()) == 0;
}

bool QDir::removeRecursively() {
    if (!exists()) {
        return true;
    }
    return RemoveTree(cleanPath(dir_path));
}

bool QDir::cd(const QString& name) {
    const auto target = cleanPath(filePath(name));
    if (!IsDirectoryPath(target)) {
        return false;
    }
    dir_path = target;
    return true;
}

bool QDir::match(const QString& filter, const QString& name) {
    for (const auto& part : filter.split(';', Qt::SkipEmptyParts)) {
        if (Wildcard(part.trimmed().str(), name.str())) {
            return true;
        }
    }
    return false;
}

bool QDir::match(const QStringList& filters, const QString& name) {
    return std::any_of(filters.begin(), filters.end(),
                       [&](const QString& f) { return match(f, name); });
}

QStringList QDir::entryList(const QStringList& name_filters, Filters filters,
                            SortFlags sort) const {
    QStringList out;
    for (const auto& info : entryInfoList(name_filters, filters, sort)) {
        out.push_back(info.fileName());
    }
    return out;
}

QList<QFileInfo> QDir::entryInfoList(Filters filters, SortFlags sort) const {
    return entryInfoList({}, filters, sort);
}

QList<QFileInfo> QDir::entryInfoList(const QStringList& name_filters, Filters filters,
                                     SortFlags sort) const {
    QList<QFileInfo> out;
    for (const auto& name : ListDirectory(dir_path)) {
        const auto full = filePath(QString::fromStdString(name));
        if (AcceptEntry(full, name, name_filters, filters)) {
            out.push_back(QFileInfo(full));
        }
    }
    if (sort == NoSort) {
        sort = Name;
    }
    const int by = sort & SortByMask;
    if (by != Unsorted) {
        std::stable_sort(out.begin(), out.end(), [&](const QFileInfo& a, const QFileInfo& b) {
            if (by == Time) {
                return a.lastModified() > b.lastModified();
            }
            if (by == Size) {
                return a.size() > b.size();
            }
            if (sort & IgnoreCase) {
                return a.fileName().compare(b.fileName(), Qt::CaseInsensitive) < 0;
            }
            return a.fileName() < b.fileName();
        });
    }
    if (sort & DirsFirst) {
        std::stable_partition(out.begin(), out.end(), [](const QFileInfo& i) { return i.isDir(); });
    }
    if (sort & Reversed) {
        std::reverse(out.begin(), out.end());
    }
    return out;
}

// QFileInfo

bool QFileInfo::exists(const QString& file) {
    return QFile::exists(file);
}

bool QFileInfo::isFile() const {
    struct stat st {};
    return StatPath(file, st) && S_ISREG(st.st_mode);
}

bool QFileInfo::isDir() const {
    return IsDirectoryPath(file);
}

bool QFileInfo::isSymLink() const {
    struct stat st {};
    return LstatPath(file, st) && S_ISLNK(st.st_mode);
}

bool QFileInfo::isReadable() const {
    return AccessPath(file, R_OK);
}

bool QFileInfo::isWritable() const {
    return AccessPath(file, W_OK);
}

bool QFileInfo::isExecutable() const {
    return AccessPath(file, X_OK);
}

qint64 QFileInfo::size() const {
    struct stat st {};
    return StatPath(file, st) ? static_cast<qint64>(st.st_size) : 0;
}

QDateTime QFileInfo::lastModified() const {
    struct stat st {};
    if (!StatPath(file, st)) {
        return {};
    }
    return QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(st.st_mtime) * 1000);
}

QString QFileInfo::fileName() const {
    const auto at = file.lastIndexOf(QChar('/'));
    return at < 0 ? file : file.mid(at + 1);
}

QString QFileInfo::baseName() const {
    const auto name = fileName();
    const auto at = name.indexOf(QChar('.'));
    return at < 0 ? name : name.left(at);
}

QString QFileInfo::completeBaseName() const {
    const auto name = fileName();
    const auto at = name.lastIndexOf(QChar('.'));
    return at < 0 ? name : name.left(at);
}

QString QFileInfo::suffix() const {
    const auto name = fileName();
    const auto at = name.lastIndexOf(QChar('.'));
    return at < 0 ? QString{} : name.mid(at + 1);
}

QString QFileInfo::completeSuffix() const {
    const auto name = fileName();
    const auto at = name.indexOf(QChar('.'));
    return at < 0 ? QString{} : name.mid(at + 1);
}

QString QFileInfo::path() const {
    const auto at = file.lastIndexOf(QChar('/'));
    if (at < 0) {
        return ".";
    }
    if (at == 0) {
        return "/";
    }
    return file.left(at);
}

QString QFileInfo::absoluteFilePath() const {
    return QDir::cleanPath(QDir().absoluteFilePath(file));
}

QString QFileInfo::absolutePath() const {
    return QFileInfo(absoluteFilePath()).path();
}

QString QFileInfo::canonicalFilePath() const {
    if (!exists()) {
        return {};
    }
#ifdef __SWITCH__
    return absoluteFilePath();
#else
    char buffer[4096];
    return ::realpath(file.c_str(), buffer) ? QString(buffer) : absoluteFilePath();
#endif
}

QString QFileInfo::canonicalPath() const {
    const auto canonical = canonicalFilePath();
    return canonical.isEmpty() ? QString{} : QFileInfo(canonical).path();
}

QString QFileInfo::symLinkTarget() const {
#ifdef __SWITCH__
    return {};
#else
    char buffer[4096];
    const auto n = ::readlink(file.c_str(), buffer, sizeof(buffer) - 1);
    return n < 0 ? QString{} : QString(buffer, n);
#endif
}

// QDirIterator

QDirIterator::QDirIterator(const QString& path, const QStringList& name_filters,
                           QDir::Filters filters, IteratorFlags flags)
    : root{path} {
    if (filters == QDir::NoFilter) {
        filters = QDir::AllEntries;
    }
    const std::function<void(const QString&)> walk = [&](const QString& dir) {
        for (const auto& name : ListDirectory(dir)) {
            const QString full = dir.endsWith('/') ? dir + QString::fromStdString(name)
                                                   : dir + "/" + QString::fromStdString(name);
            if (AcceptEntry(full, name, name_filters, filters)) {
                entries.push_back(full);
            }
            if ((flags & Subdirectories) && IsDirectoryPath(full)) {
                if (!(flags & FollowSymlinks)) {
                    struct stat st {};
                    if (LstatPath(full, st) && S_ISLNK(st.st_mode)) {
                        continue;
                    }
                }
                if (!(filters & QDir::Hidden) && !name.empty() && name.front() == '.') {
                    continue;
                }
                walk(full);
            }
        }
    };
    walk(path);
}

// QTemporaryDir

QTemporaryDir::QTemporaryDir() : QTemporaryDir(QDir::tempPath() + "/qtcompat-XXXXXX") {}

QTemporaryDir::QTemporaryDir(const QString& template_path) {
    QString pattern = template_path;
    if (!pattern.contains("XXXXXX")) {
        pattern += "-XXXXXX";
    }
    const auto at = pattern.lastIndexOf("XXXXXX");
    const QString parent = QFileInfo(pattern).path();
    if (!QDir().mkpath(parent)) {
        return;
    }
    static constexpr char Alphabet[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    for (int attempt = 0; attempt < 64; ++attempt) {
        QString candidate = pattern;
        std::string suffix;
        for (int i = 0; i < 6; ++i) {
            suffix += Alphabet[Random()() % (sizeof(Alphabet) - 1)];
        }
        candidate.replace(at, 6, QString::fromStdString(suffix));
        if (::mkdir(candidate.c_str(), 0700) == 0) {
            dir_path = candidate;
            valid = true;
            return;
        }
        if (errno != EEXIST) {
            return;
        }
    }
}

QTemporaryDir::~QTemporaryDir() {
    if (valid && auto_remove) {
        remove();
    }
}

bool QTemporaryDir::remove() {
    if (!valid) {
        return false;
    }
    const bool ok = RemoveTree(dir_path);
    if (ok) {
        valid = false;
    }
    return ok;
}

// QLockFile

bool QLockFile::tryLock(int timeout_ms) {
    if (locked) {
        return true;
    }
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(std::max(0, timeout_ms));
    while (true) {
        const int fd = ::open(name.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0644);
        if (fd >= 0) {
            ::close(fd);
            locked = true;
            return true;
        }
        if (errno != EEXIST) {
            return false;
        }
        if (timeout_ms >= 0 && std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void QLockFile::unlock() {
    if (locked) {
        ::unlink(name.c_str());
        locked = false;
    }
}

// QDateTime

qint64 QDateTime::currentMSecsSinceEpoch() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

QDateTime QDateTime::currentDateTime() {
    return fromMSecsSinceEpoch(currentMSecsSinceEpoch(), false);
}

QDateTime QDateTime::currentDateTimeUtc() {
    return fromMSecsSinceEpoch(currentMSecsSinceEpoch(), true);
}

QString QDateTime::toString(const QString& format) const {
    return QString::fromStdString(FormatTime(format.str(), msecs, utc));
}

QString QDateTime::toString(Qt::DateFormat format) const {
    switch (format) {
    case Qt::ISODate:
        return QString::fromStdString(FormatTime("yyyy-MM-ddTHH:mm:ss", msecs, utc) +
                                      (utc ? "Z" : ""));
    case Qt::ISODateWithMs:
        return QString::fromStdString(FormatTime("yyyy-MM-ddTHH:mm:ss.zzz", msecs, utc) +
                                      (utc ? "Z" : ""));
    default:
        return QString::fromStdString(FormatTime("yyyy-MM-dd HH:mm:ss", msecs, utc));
    }
}

// QCryptographicHash

struct QCryptographicHash::State {
    Sha256State sha;
};

QCryptographicHash::QCryptographicHash(Algorithm) : state{std::make_unique<State>()} {}
QCryptographicHash::~QCryptographicHash() = default;

void QCryptographicHash::addData(QByteArrayView data) {
    state->sha.Update(reinterpret_cast<const std::uint8_t*>(data.data()),
                      static_cast<std::size_t>(data.size()));
}

void QCryptographicHash::reset() {
    state->sha = {};
}

QByteArray QCryptographicHash::result() const {
    const auto digest = state->sha.Final();
    return QByteArray{reinterpret_cast<const char*>(digest.data()),
                      static_cast<qsizetype>(digest.size())};
}

QByteArray QCryptographicHash::hash(QByteArrayView data, Algorithm method) {
    QCryptographicHash h{method};
    h.addData(data);
    return h.result();
}

// QUuid

QUuid::QUuid(const QString& text) {
    std::string hex;
    for (const char c : text.str()) {
        if (c == '{' || c == '}' || c == '-') {
            continue;
        }
        hex += c;
    }
    if (hex.size() != 32) {
        return;
    }
    const auto bytes = QByteArray::fromHex(QByteArray{hex});
    if (bytes.size() != 16) {
        return;
    }
    // Reject strings fromHex would have silently skipped.
    if (QString::fromStdString(hex).toLower() != QString::fromUtf8(bytes.toHex())) {
        return;
    }
    std::memcpy(data.data(), bytes.constData(), 16);
}

QUuid QUuid::createUuid() {
    QUuid id;
    auto& rng = Random();
    for (std::size_t i = 0; i < 16; i += 8) {
        const auto v = rng();
        std::memcpy(id.data.data() + i, &v, 8);
    }
    id.data[6] = static_cast<std::uint8_t>((id.data[6] & 0x0f) | 0x40);
    id.data[8] = static_cast<std::uint8_t>((id.data[8] & 0x3f) | 0x80);
    return id;
}

QUuid QUuid::fromRfc4122(QByteArrayView bytes) {
    QUuid id;
    if (bytes.size() == 16) {
        std::memcpy(id.data.data(), bytes.data(), 16);
    }
    return id;
}

bool QUuid::isNull() const {
    return std::all_of(data.begin(), data.end(), [](std::uint8_t b) { return b == 0; });
}

QString QUuid::toString(StringFormat format) const {
    std::string hex = toRfc4122().toHex().toStdString();
    if (format == Id128) {
        return QString::fromStdString(hex);
    }
    hex.insert(20, "-");
    hex.insert(16, "-");
    hex.insert(12, "-");
    hex.insert(8, "-");
    return QString::fromStdString(format == WithBraces ? "{" + hex + "}" : hex);
}

// QRegularExpression

bool QRegularExpression::isValid() const {
    try {
        std::regex{pattern_text.str()};
        return true;
    } catch (const std::regex_error&) {
        return false;
    }
}

QRegularExpressionMatch QRegularExpression::match(const QString& subject) const {
    QRegularExpressionMatch result;
    try {
        const std::regex re{pattern_text.str()};
        std::smatch m;
        const std::string& s = subject.str();
        if (std::regex_search(s, m, re)) {
            result.matched = true;
            for (const auto& group : m) {
                result.groups.push_back(QString::fromStdString(group.str()));
            }
        }
    } catch (const std::regex_error&) {
    }
    return result;
}

// QDataStream

int QDataStream::readRawData(char* data, int length) {
    if (output || length < 0) {
        return -1;
    }
    const std::size_t available = static_cast<std::size_t>(input.size()) - position;
    const std::size_t n = std::min(available, static_cast<std::size_t>(length));
    std::memcpy(data, input.constData() + position, n);
    position += n;
    if (n < static_cast<std::size_t>(length)) {
        stream_status = ReadPastEnd;
    }
    return static_cast<int>(n);
}

int QDataStream::writeRawData(const char* data, int length) {
    if (!output || length < 0) {
        stream_status = WriteFailed;
        return -1;
    }
    output->append(data, length);
    return length;
}

int QDataStream::skipRawData(int length) {
    const std::size_t available = static_cast<std::size_t>(input.size()) - position;
    const std::size_t n = std::min(available, static_cast<std::size_t>(std::max(0, length)));
    position += n;
    return static_cast<int>(n);
}
