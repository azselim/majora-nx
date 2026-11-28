// SPDX-License-Identifier: GPL-2.0-or-later
// The subset of Qt Core used by src/mm3d, for frontends that have no Qt runtime (Switch).
// Strings are UTF-8, so sizes and indices count bytes rather than UTF-16 code units.
// JSON objects keep keys sorted and serialize like QJsonDocument. Files use POSIX I/O.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <json.hpp>

using qsizetype = std::ptrdiff_t;
using qint8 = std::int8_t;
using quint8 = std::uint8_t;
using qint16 = std::int16_t;
using quint16 = std::uint16_t;
using qint32 = std::int32_t;
using quint32 = std::uint32_t;
using qint64 = std::int64_t;
using quint64 = std::uint64_t;
using qreal = double;
using qlonglong = long long;
using qulonglong = unsigned long long;

template <class T>
class QList;
using uint = unsigned int;

#define QStringLiteral(str) QString(str)
#define QByteArrayLiteral(str) QByteArray(str)
#define Q_UNUSED(x) (void)(x)

namespace Qt {
enum SplitBehaviorFlags { KeepEmptyParts = 0, SkipEmptyParts = 1 };
using SplitBehavior = SplitBehaviorFlags;
enum CaseSensitivity { CaseInsensitive = 0, CaseSensitive = 1 };
enum DateFormat { TextDate = 0, ISODate = 1, ISODateWithMs = 9 };
} // namespace Qt

class QString;
class QByteArray;

class QChar {
public:
    constexpr QChar() = default;
    constexpr QChar(char c) : ch{static_cast<char32_t>(static_cast<unsigned char>(c))} {}
    constexpr QChar(char16_t c) : ch{c} {}
    constexpr QChar(char32_t c) : ch{c} {}
    constexpr QChar(int c) : ch{static_cast<char32_t>(c)} {}
    constexpr QChar(unsigned c) : ch{static_cast<char32_t>(c)} {}
    constexpr char32_t unicode() const {
        return ch;
    }
    constexpr char toLatin1() const {
        return ch < 0x100 ? static_cast<char>(ch) : '?';
    }
    constexpr bool isDigit() const {
        return ch >= '0' && ch <= '9';
    }
    constexpr bool isLetter() const {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch >= 0x80;
    }
    constexpr bool isLetterOrNumber() const {
        return isLetter() || isDigit();
    }
    constexpr bool isSpace() const {
        return ch == ' ' || (ch >= '\t' && ch <= '\r');
    }
    constexpr bool isPrint() const {
        return ch >= 0x20 && ch != 0x7f;
    }
    constexpr bool isNull() const {
        return ch == 0;
    }
    constexpr QChar toLower() const {
        return (ch >= 'A' && ch <= 'Z') ? QChar(static_cast<char32_t>(ch + 32)) : *this;
    }
    constexpr QChar toUpper() const {
        return (ch >= 'a' && ch <= 'z') ? QChar(static_cast<char32_t>(ch - 32)) : *this;
    }
    friend constexpr bool operator==(QChar a, QChar b) {
        return a.ch == b.ch;
    }
    friend constexpr auto operator<=>(QChar a, QChar b) {
        return a.ch <=> b.ch;
    }

private:
    char32_t ch{};
};
using QLatin1Char = QChar;

class QByteArray {
public:
    QByteArray() = default;
    QByteArray(const char* data) : bytes{data ? data : ""} {}
    QByteArray(const char* data, qsizetype size)
        : bytes{data ? std::string(data, size < 0 ? std::char_traits<char>::length(data)
                                                  : static_cast<std::size_t>(size))
                     : std::string{}} {}
    QByteArray(qsizetype size, char fill) : bytes(static_cast<std::size_t>(size), fill) {}
    explicit QByteArray(std::string data) : bytes{std::move(data)} {}

    static QByteArray fromStdString(const std::string& s) {
        return QByteArray{s};
    }
    static QByteArray fromRawData(const char* data, qsizetype size) {
        return QByteArray{data, size};
    }
    static QByteArray fromHex(const QByteArray& hex);
    static QByteArray fromBase64(const QByteArray& base64);
    static QByteArray number(long long value) {
        return QByteArray{std::to_string(value)};
    }

    std::string toStdString() const {
        return bytes;
    }
    const std::string& str() const {
        return bytes;
    }
    std::string& str() {
        return bytes;
    }
    QByteArray toHex() const;
    QByteArray toBase64() const;

    const char* constData() const {
        return bytes.c_str();
    }
    const char* data() const {
        return bytes.c_str();
    }
    char* data() {
        return bytes.data();
    }
    qsizetype size() const {
        return static_cast<qsizetype>(bytes.size());
    }
    qsizetype length() const {
        return size();
    }
    qsizetype count() const {
        return size();
    }
    bool isEmpty() const {
        return bytes.empty();
    }
    bool isNull() const {
        return bytes.empty();
    }
    void clear() {
        bytes.clear();
    }
    void resize(qsizetype size) {
        bytes.resize(static_cast<std::size_t>(std::max<qsizetype>(0, size)));
    }
    void resize(qsizetype size, char fill) {
        bytes.resize(static_cast<std::size_t>(std::max<qsizetype>(0, size)), fill);
    }
    void reserve(qsizetype size) {
        bytes.reserve(static_cast<std::size_t>(size));
    }
    QByteArray& fill(char c, qsizetype size = -1) {
        if (size >= 0) {
            bytes.assign(static_cast<std::size_t>(size), c);
        } else {
            std::fill(bytes.begin(), bytes.end(), c);
        }
        return *this;
    }
    void chop(qsizetype n) {
        bytes.resize(n >= size() ? 0 : bytes.size() - static_cast<std::size_t>(n));
    }
    void truncate(qsizetype n) {
        if (n < size()) {
            bytes.resize(static_cast<std::size_t>(std::max<qsizetype>(0, n)));
        }
    }

    QByteArray mid(qsizetype pos, qsizetype len = -1) const;
    QByteArray left(qsizetype n) const {
        return mid(0, n);
    }
    QByteArray right(qsizetype n) const {
        return n >= size() ? *this : mid(size() - std::max<qsizetype>(0, n));
    }
    QByteArray first(qsizetype n) const {
        return left(n);
    }
    QByteArray last(qsizetype n) const {
        return right(n);
    }
    QByteArray sliced(qsizetype pos) const {
        return mid(pos);
    }
    QByteArray sliced(qsizetype pos, qsizetype n) const {
        return mid(pos, n);
    }
    QByteArray chopped(qsizetype n) const {
        return left(size() - n);
    }
    QByteArray trimmed() const;
    bool startsWith(const QByteArray& s) const {
        return bytes.starts_with(s.bytes);
    }
    bool startsWith(char c) const {
        return !bytes.empty() && bytes.front() == c;
    }
    bool endsWith(const QByteArray& s) const {
        return bytes.ends_with(s.bytes);
    }
    bool endsWith(char c) const {
        return !bytes.empty() && bytes.back() == c;
    }
    bool contains(const QByteArray& s) const {
        return bytes.find(s.bytes) != std::string::npos;
    }
    bool contains(char c) const {
        return bytes.find(c) != std::string::npos;
    }
    qsizetype indexOf(const QByteArray& s, qsizetype from = 0) const;
    qsizetype indexOf(char c, qsizetype from = 0) const;
    QList<QByteArray> split(char sep) const;

    char at(qsizetype i) const {
        return bytes[static_cast<std::size_t>(i)];
    }
    char operator[](qsizetype i) const {
        return at(i);
    }
    char& operator[](qsizetype i) {
        return bytes[static_cast<std::size_t>(i)];
    }
    char front() const {
        return bytes.front();
    }
    char back() const {
        return bytes.back();
    }

    QByteArray& append(const QByteArray& s) {
        bytes += s.bytes;
        return *this;
    }
    QByteArray& append(const char* s) {
        bytes += s;
        return *this;
    }
    QByteArray& append(const char* s, qsizetype n) {
        bytes.append(s, static_cast<std::size_t>(n));
        return *this;
    }
    QByteArray& append(char c) {
        bytes += c;
        return *this;
    }
    QByteArray& append(qsizetype n, char c) {
        bytes.append(static_cast<std::size_t>(n), c);
        return *this;
    }
    QByteArray& prepend(const QByteArray& s) {
        bytes.insert(0, s.bytes);
        return *this;
    }
    void push_back(char c) {
        bytes.push_back(c);
    }
    void push_back(const QByteArray& s) {
        bytes += s.bytes;
    }
    QByteArray& operator+=(const QByteArray& s) {
        return append(s);
    }
    QByteArray& operator+=(const char* s) {
        return append(s);
    }
    QByteArray& operator+=(char c) {
        return append(c);
    }

    int toInt(bool* ok = nullptr, int base = 10) const;
    double toDouble(bool* ok = nullptr) const;

    auto begin() {
        return bytes.begin();
    }
    auto end() {
        return bytes.end();
    }
    auto begin() const {
        return bytes.begin();
    }
    auto end() const {
        return bytes.end();
    }
    auto cbegin() const {
        return bytes.cbegin();
    }
    auto cend() const {
        return bytes.cend();
    }

    friend QByteArray operator+(QByteArray a, const QByteArray& b) {
        return a.append(b);
    }
    friend QByteArray operator+(QByteArray a, const char* b) {
        return a.append(b);
    }
    friend QByteArray operator+(const char* a, const QByteArray& b) {
        return QByteArray(a).append(b);
    }
    friend QByteArray operator+(QByteArray a, char b) {
        return a.append(b);
    }
    friend bool operator==(const QByteArray& a, const QByteArray& b) {
        return a.bytes == b.bytes;
    }
    friend bool operator==(const QByteArray& a, const char* b) {
        return a.bytes == b;
    }
    friend auto operator<=>(const QByteArray& a, const QByteArray& b) {
        return a.bytes <=> b.bytes;
    }

private:
    std::string bytes;
};

class QByteArrayView {
public:
    constexpr QByteArrayView() = default;
    QByteArrayView(const char* data, qsizetype size)
        : view{data, static_cast<std::size_t>(size)} {}
    QByteArrayView(const unsigned char* data, qsizetype size)
        : view{reinterpret_cast<const char*>(data), static_cast<std::size_t>(size)} {}
    QByteArrayView(const QByteArray& bytes)
        : view{bytes.constData(), static_cast<std::size_t>(bytes.size())} {}
    QByteArrayView(const char* data) : view{data} {}
    const char* data() const {
        return view.data();
    }
    qsizetype size() const {
        return static_cast<qsizetype>(view.size());
    }
    QByteArray toByteArray() const {
        return QByteArray{view.data(), size()};
    }

private:
    std::string_view view;
};

class QStringList;

class QString {
public:
    QString() = default;
    QString(const char* s) : text{s ? s : ""} {}
    QString(const char* s, qsizetype n) : text{s, static_cast<std::size_t>(n)} {}
    QString(const char8_t* s) : text{reinterpret_cast<const char*>(s)} {}
    QString(QChar c) {
        Append(c);
    }
    QString(qsizetype n, QChar c) {
        for (qsizetype i = 0; i < n; ++i) {
            Append(c);
        }
    }
    explicit QString(const QByteArray& bytes) : text{bytes.toStdString()} {}

    static QString fromStdString(const std::string& s) {
        return FromStd(s);
    }
    static QString fromUtf8(const char* s, qsizetype n = -1) {
        return n < 0 ? QString(s) : QString(s, n);
    }
    static QString fromUtf8(const QByteArray& bytes) {
        return FromStd(bytes.toStdString());
    }
    static QString fromUtf8(QByteArrayView bytes) {
        return QString(bytes.data(), bytes.size());
    }
    static QString fromLatin1(const char* s, qsizetype n = -1);
    static QString fromLatin1(const QByteArray& bytes) {
        return fromLatin1(bytes.constData(), bytes.size());
    }
    static QString fromLocal8Bit(const char* s, qsizetype n = -1) {
        return fromUtf8(s, n);
    }
    static QString fromLocal8Bit(const QByteArray& bytes) {
        return fromUtf8(bytes);
    }
    static QString number(int n, int base = 10) {
        return number(static_cast<long long>(n), base);
    }
    static QString number(unsigned n, int base = 10) {
        return number(static_cast<unsigned long long>(n), base);
    }
    static QString number(long n, int base = 10) {
        return number(static_cast<long long>(n), base);
    }
    static QString number(unsigned long n, int base = 10) {
        return number(static_cast<unsigned long long>(n), base);
    }
    static QString number(long long n, int base = 10);
    static QString number(unsigned long long n, int base = 10);
    static QString number(double n, char format = 'g', int precision = 6);
    static QString number(float n, char format = 'g', int precision = 6) {
        return number(static_cast<double>(n), format, precision);
    }

    std::string toStdString() const {
        return text;
    }
    const std::string& str() const {
        return text;
    }
    QByteArray toUtf8() const {
        return QByteArray{text};
    }
    QByteArray toLatin1() const;
    QByteArray toLocal8Bit() const {
        return toUtf8();
    }
    const char* c_str() const {
        return text.c_str();
    }

    bool isEmpty() const {
        return text.empty();
    }
    bool isNull() const {
        return text.empty();
    }
    qsizetype size() const {
        return static_cast<qsizetype>(text.size());
    }
    qsizetype length() const {
        return size();
    }
    qsizetype count() const {
        return size();
    }
    void clear() {
        text.clear();
    }
    void reserve(qsizetype n) {
        text.reserve(static_cast<std::size_t>(n));
    }
    void resize(qsizetype n) {
        text.resize(static_cast<std::size_t>(std::max<qsizetype>(0, n)));
    }
    void chop(qsizetype n) {
        text.resize(n >= size() ? 0 : text.size() - static_cast<std::size_t>(n));
    }
    void truncate(qsizetype n) {
        if (n < size()) {
            text.resize(static_cast<std::size_t>(std::max<qsizetype>(0, n)));
        }
    }

    QChar at(qsizetype i) const {
        return QChar(text[static_cast<std::size_t>(i)]);
    }
    QChar operator[](qsizetype i) const {
        return at(i);
    }
    QChar front() const {
        return QChar(text.front());
    }
    QChar back() const {
        return QChar(text.back());
    }
    QChar first() const {
        return front();
    }
    QChar last() const {
        return back();
    }

    QString arg(const QString& a, int field_width = 0, QChar fill = QChar(' ')) const;
    QString arg(const char* a, int field_width = 0, QChar fill = QChar(' ')) const {
        return arg(QString(a), field_width, fill);
    }
    QString arg(const std::string& a) const {
        return arg(FromStd(a));
    }
    QString arg(QChar a) const {
        return arg(QString(a));
    }
    QString arg(char a) const {
        return arg(QString(QChar(a)));
    }
    QString arg(int a, int field_width = 0, int base = 10, QChar fill = QChar(' ')) const {
        return arg(number(a, base), field_width, fill);
    }
    QString arg(unsigned a, int field_width = 0, int base = 10, QChar fill = QChar(' ')) const {
        return arg(number(a, base), field_width, fill);
    }
    QString arg(long a, int field_width = 0, int base = 10, QChar fill = QChar(' ')) const {
        return arg(number(a, base), field_width, fill);
    }
    QString arg(unsigned long a, int field_width = 0, int base = 10,
                QChar fill = QChar(' ')) const {
        return arg(number(a, base), field_width, fill);
    }
    QString arg(long long a, int field_width = 0, int base = 10, QChar fill = QChar(' ')) const {
        return arg(number(a, base), field_width, fill);
    }
    QString arg(unsigned long long a, int field_width = 0, int base = 10,
                QChar fill = QChar(' ')) const {
        return arg(number(a, base), field_width, fill);
    }
    QString arg(short a, int field_width = 0, int base = 10, QChar fill = QChar(' ')) const {
        return arg(static_cast<int>(a), field_width, base, fill);
    }
    QString arg(unsigned short a, int field_width = 0, int base = 10,
                QChar fill = QChar(' ')) const {
        return arg(static_cast<unsigned>(a), field_width, base, fill);
    }
    QString arg(double a, int field_width = 0, char format = 'g', int precision = -1,
                QChar fill = QChar(' ')) const {
        return arg(number(a, format, precision < 0 ? 6 : precision), field_width, fill);
    }
    QString arg(float a, int field_width = 0, char format = 'g', int precision = -1,
                QChar fill = QChar(' ')) const {
        return arg(static_cast<double>(a), field_width, format, precision, fill);
    }
    template <class A, class B, class... Rest>
    QString arg(const A& a, const B& b, const Rest&... rest) const
        requires(std::is_convertible_v<A, QString> && std::is_convertible_v<B, QString>)
    {
        return arg(QString(a)).arg(b, rest...);
    }

    bool startsWith(const QString& s, Qt::CaseSensitivity cs = Qt::CaseSensitive) const;
    bool startsWith(QChar c) const {
        return !text.empty() && QChar(text.front()) == c;
    }
    bool endsWith(const QString& s, Qt::CaseSensitivity cs = Qt::CaseSensitive) const;
    bool endsWith(QChar c) const {
        return !text.empty() && QChar(text.back()) == c;
    }
    bool contains(const QString& s, Qt::CaseSensitivity cs = Qt::CaseSensitive) const {
        return indexOf(s, 0, cs) >= 0;
    }
    bool contains(QChar c, Qt::CaseSensitivity cs = Qt::CaseSensitive) const {
        return indexOf(QString(c), 0, cs) >= 0;
    }
    qsizetype indexOf(const QString& s, qsizetype from = 0,
                      Qt::CaseSensitivity cs = Qt::CaseSensitive) const;
    qsizetype indexOf(QChar c, qsizetype from = 0,
                      Qt::CaseSensitivity cs = Qt::CaseSensitive) const {
        return indexOf(QString(c), from, cs);
    }
    qsizetype lastIndexOf(const QString& s, qsizetype from = -1,
                          Qt::CaseSensitivity cs = Qt::CaseSensitive) const;
    qsizetype lastIndexOf(QChar c, qsizetype from = -1,
                          Qt::CaseSensitivity cs = Qt::CaseSensitive) const {
        return lastIndexOf(QString(c), from, cs);
    }
    qsizetype count(const QString& s) const;
    int compare(const QString& other, Qt::CaseSensitivity cs = Qt::CaseSensitive) const;

    QString mid(qsizetype pos, qsizetype n = -1) const;
    QString left(qsizetype n) const {
        return mid(0, n);
    }
    QString right(qsizetype n) const {
        return n >= size() ? *this : mid(size() - std::max<qsizetype>(0, n));
    }
    QString first(qsizetype n) const {
        return left(n);
    }
    QString last(qsizetype n) const {
        return right(n);
    }
    QString sliced(qsizetype pos) const {
        return mid(pos);
    }
    QString sliced(qsizetype pos, qsizetype n) const {
        return mid(pos, n);
    }
    QString chopped(qsizetype n) const {
        return left(size() - n);
    }
    QString trimmed() const;
    QString simplified() const;
    QString toLower() const;
    QString toUpper() const;
    QString repeated(qsizetype times) const;
    QString leftJustified(qsizetype width, QChar fill = QChar(' '), bool truncate = false) const;
    QString rightJustified(qsizetype width, QChar fill = QChar(' '), bool truncate = false) const;
    QString section(const QString& sep, qsizetype start, qsizetype end = -1) const;
    QString section(QChar sep, qsizetype start, qsizetype end = -1) const {
        return section(QString(sep), start, end);
    }
    QStringList split(const QString& sep, Qt::SplitBehavior behavior = Qt::KeepEmptyParts,
                      Qt::CaseSensitivity cs = Qt::CaseSensitive) const;
    QStringList split(QChar sep, Qt::SplitBehavior behavior = Qt::KeepEmptyParts,
                      Qt::CaseSensitivity cs = Qt::CaseSensitive) const;

    QString& replace(const QString& before, const QString& after,
                     Qt::CaseSensitivity cs = Qt::CaseSensitive);
    QString& replace(QChar before, QChar after) {
        return replace(QString(before), QString(after));
    }
    QString& replace(qsizetype pos, qsizetype n, const QString& after) {
        text.replace(static_cast<std::size_t>(pos), static_cast<std::size_t>(n), after.text);
        return *this;
    }
    QString& remove(const QString& s, Qt::CaseSensitivity cs = Qt::CaseSensitive) {
        return replace(s, QString{}, cs);
    }
    QString& remove(QChar c) {
        return replace(QString(c), QString{});
    }
    QString& remove(qsizetype pos, qsizetype n) {
        text.erase(static_cast<std::size_t>(pos), static_cast<std::size_t>(n));
        return *this;
    }
    QString& insert(qsizetype pos, const QString& s) {
        text.insert(static_cast<std::size_t>(pos), s.text);
        return *this;
    }
    QString& append(const QString& s) {
        text += s.text;
        return *this;
    }
    QString& append(QChar c) {
        Append(c);
        return *this;
    }
    QString& prepend(const QString& s) {
        text.insert(0, s.text);
        return *this;
    }
    void push_back(QChar c) {
        Append(c);
    }
    void push_back(const QString& s) {
        text += s.text;
    }

    int toInt(bool* ok = nullptr, int base = 10) const;
    unsigned toUInt(bool* ok = nullptr, int base = 10) const;
    long toLong(bool* ok = nullptr, int base = 10) const {
        return static_cast<long>(toLongLong(ok, base));
    }
    qint64 toLongLong(bool* ok = nullptr, int base = 10) const;
    quint64 toULongLong(bool* ok = nullptr, int base = 10) const;
    double toDouble(bool* ok = nullptr) const;
    float toFloat(bool* ok = nullptr) const {
        return static_cast<float>(toDouble(ok));
    }

    QString& operator+=(const QString& s) {
        text += s.text;
        return *this;
    }
    QString& operator+=(const char* s) {
        text += s;
        return *this;
    }
    QString& operator+=(QChar c) {
        Append(c);
        return *this;
    }
    QString& operator+=(char c) {
        text += c;
        return *this;
    }

    auto begin() const {
        return text.begin();
    }
    auto end() const {
        return text.end();
    }

    friend QString operator+(QString a, const QString& b) {
        return a += b;
    }
    friend QString operator+(QString a, const char* b) {
        return a += b;
    }
    friend QString operator+(const char* a, const QString& b) {
        return QString(a) += b;
    }
    friend QString operator+(QString a, QChar b) {
        return a += b;
    }
    friend QString operator+(QChar a, const QString& b) {
        return QString(a) += b;
    }
    friend QString operator+(QString a, char b) {
        return a += b;
    }
    friend bool operator==(const QString& a, const QString& b) {
        return a.text == b.text;
    }
    friend bool operator==(const QString& a, const char* b) {
        return a.text == b;
    }
    friend auto operator<=>(const QString& a, const QString& b) {
        return a.text <=> b.text;
    }

private:
    static QString FromStd(const std::string& s) {
        QString r;
        r.text = s;
        return r;
    }
    void Append(QChar c);

    std::string text;
};
using QLatin1String = QString;
using QLatin1StringView = QString;
using QStringView = QString;
using QAnyStringView = QString;

template <>
struct std::hash<QString> {
    std::size_t operator()(const QString& s) const noexcept {
        return std::hash<std::string>{}(s.str());
    }
};

template <class T>
class QList : public std::vector<T> {
public:
    using std::vector<T>::vector;
    QList() = default;
    QList(std::vector<T> v) : std::vector<T>(std::move(v)) {}

    qsizetype size() const {
        return static_cast<qsizetype>(std::vector<T>::size());
    }
    qsizetype length() const {
        return size();
    }
    qsizetype count() const {
        return size();
    }
    bool isEmpty() const {
        return this->empty();
    }
    const T& at(qsizetype i) const {
        return (*this)[static_cast<std::size_t>(i)];
    }
    T value(qsizetype i, const T& fallback = T{}) const {
        return i >= 0 && i < size() ? at(i) : fallback;
    }
    T& first() {
        return this->front();
    }
    const T& first() const {
        return this->front();
    }
    T& last() {
        return this->back();
    }
    const T& last() const {
        return this->back();
    }
    void append(const T& v) {
        this->push_back(v);
    }
    void append(const QList& v) {
        this->insert(this->end(), v.begin(), v.end());
    }
    void prepend(const T& v) {
        this->insert(this->begin(), v);
    }
    void removeAt(qsizetype i) {
        this->erase(this->begin() + i);
    }
    void removeFirst() {
        this->erase(this->begin());
    }
    void removeLast() {
        this->pop_back();
    }
    T takeFirst() {
        T v = std::move(this->front());
        removeFirst();
        return v;
    }
    T takeLast() {
        T v = std::move(this->back());
        this->pop_back();
        return v;
    }
    bool contains(const T& v) const {
        return std::find(this->begin(), this->end(), v) != this->end();
    }
    qsizetype indexOf(const T& v) const {
        const auto it = std::find(this->begin(), this->end(), v);
        return it == this->end() ? -1 : it - this->begin();
    }
    QList& operator<<(const T& v) {
        this->push_back(v);
        return *this;
    }
};

class QStringList : public QList<QString> {
public:
    using QList<QString>::QList;
    QStringList() = default;
    QStringList(std::initializer_list<QString> list) : QList<QString>(list) {}
    QString join(const QString& sep) const;
    QString join(QChar sep) const {
        return join(QString(sep));
    }
    bool contains(const QString& s, Qt::CaseSensitivity cs = Qt::CaseSensitive) const;
    QStringList& operator<<(const QString& v) {
        push_back(v);
        return *this;
    }
};

template <class T>
class QSet : public std::set<T> {
public:
    using std::set<T>::set;
    bool contains(const T& v) const {
        return this->find(v) != this->end();
    }
    void insert(const T& v) {
        std::set<T>::insert(v);
    }
    bool remove(const T& v) {
        return this->erase(v) > 0;
    }
    bool isEmpty() const {
        return this->empty();
    }
    qsizetype size() const {
        return static_cast<qsizetype>(std::set<T>::size());
    }
    QList<T> values() const {
        return QList<T>(std::vector<T>(this->begin(), this->end()));
    }
};

template <class K, class V>
class QMap : public std::map<K, V> {
public:
    using std::map<K, V>::map;
    bool contains(const K& k) const {
        return this->find(k) != this->end();
    }
    V value(const K& k, const V& fallback = V{}) const {
        const auto it = this->find(k);
        return it == this->end() ? fallback : it->second;
    }
    void insert(const K& k, const V& v) {
        this->insert_or_assign(k, v);
    }
    qsizetype remove(const K& k) {
        return static_cast<qsizetype>(this->erase(k));
    }
    QList<K> keys() const {
        QList<K> r;
        for (const auto& [k, v] : *this) {
            r.push_back(k);
        }
        return r;
    }
    bool isEmpty() const {
        return this->empty();
    }
    qsizetype size() const {
        return static_cast<qsizetype>(std::map<K, V>::size());
    }
};

// JSON

class QJsonArray;
class QJsonObject;
class QJsonValueRef;

class QJsonValue {
public:
    enum Type { Null = 0x0, Bool = 0x1, Double = 0x2, String = 0x3, Array = 0x4, Object = 0x5,
                Undefined = 0x80 };

    QJsonValue(Type type = Null);
    QJsonValue(std::nullptr_t) : QJsonValue(Null) {}
    QJsonValue(bool b) : value(b) {}
    QJsonValue(int n) : value(static_cast<double>(n)) {}
    QJsonValue(unsigned n) : value(static_cast<double>(n)) {}
    QJsonValue(long n) : value(static_cast<double>(n)) {}
    QJsonValue(unsigned long n) : value(static_cast<double>(n)) {}
    QJsonValue(long long n) : value(static_cast<double>(n)) {}
    QJsonValue(unsigned long long n) : value(static_cast<double>(n)) {}
    QJsonValue(double n) : value(n) {}
    QJsonValue(float n) : value(static_cast<double>(n)) {}
    QJsonValue(const QString& s) : value(s.str()) {}
    QJsonValue(const char* s) : value(std::string(s)) {}
    QJsonValue(const QJsonArray& a);
    QJsonValue(const QJsonObject& o);
    QJsonValue(const QJsonValueRef& r);

    static QJsonValue FromJson(nlohmann::json j) {
        QJsonValue v;
        v.value = std::move(j);
        return v;
    }
    const nlohmann::json& Json() const {
        return value;
    }

    Type type() const;
    bool isNull() const {
        return type() == Null;
    }
    bool isBool() const {
        return type() == Bool;
    }
    bool isDouble() const {
        return type() == Double;
    }
    bool isString() const {
        return type() == String;
    }
    bool isArray() const {
        return type() == Array;
    }
    bool isObject() const {
        return type() == Object;
    }
    bool isUndefined() const {
        return undefined;
    }

    bool toBool(bool fallback = false) const {
        return isBool() ? value.get<bool>() : fallback;
    }
    double toDouble(double fallback = 0) const {
        return isDouble() ? value.get<double>() : fallback;
    }
    int toInt(int fallback = 0) const;
    qint64 toInteger(qint64 fallback = 0) const;
    QString toString() const {
        return isString() ? QString::fromStdString(value.get_ref<const std::string&>())
                          : QString{};
    }
    QString toString(const QString& fallback) const {
        return isString() ? toString() : fallback;
    }
    QJsonArray toArray() const;
    QJsonArray toArray(const QJsonArray& fallback) const;
    QJsonObject toObject() const;
    QJsonObject toObject(const QJsonObject& fallback) const;

    const QJsonValue operator[](const QString& key) const;
    const QJsonValue operator[](const char* key) const {
        return (*this)[QString(key)];
    }
    const QJsonValue operator[](qsizetype i) const;
    const QJsonValue operator[](int i) const {
        return (*this)[static_cast<qsizetype>(i)];
    }

    friend bool operator==(const QJsonValue& a, const QJsonValue& b) {
        return a.undefined == b.undefined && a.value == b.value;
    }

private:
    nlohmann::json value;
    bool undefined{};
};

class QJsonValueRef {
public:
    explicit QJsonValueRef(nlohmann::json* target) : target{target} {}
    QJsonValueRef& operator=(const QJsonValue& v) {
        *target = v.Json();
        return *this;
    }
    QJsonValueRef& operator=(const QJsonValueRef& r) {
        *target = *r.target;
        return *this;
    }
    QJsonValue Get() const {
        return QJsonValue::FromJson(*target);
    }
    operator QJsonValue() const {
        return Get();
    }
    QJsonValue::Type type() const {
        return Get().type();
    }
    bool isNull() const {
        return Get().isNull();
    }
    bool isBool() const {
        return Get().isBool();
    }
    bool isDouble() const {
        return Get().isDouble();
    }
    bool isString() const {
        return Get().isString();
    }
    bool isArray() const {
        return Get().isArray();
    }
    bool isObject() const {
        return Get().isObject();
    }
    bool isUndefined() const {
        return false;
    }
    bool toBool(bool fallback = false) const {
        return Get().toBool(fallback);
    }
    double toDouble(double fallback = 0) const {
        return Get().toDouble(fallback);
    }
    int toInt(int fallback = 0) const {
        return Get().toInt(fallback);
    }
    qint64 toInteger(qint64 fallback = 0) const {
        return Get().toInteger(fallback);
    }
    QString toString() const {
        return Get().toString();
    }
    QString toString(const QString& fallback) const {
        return Get().toString(fallback);
    }
    QJsonArray toArray() const;
    QJsonObject toObject() const;
    const QJsonValue operator[](const QString& key) const {
        return Get()[key];
    }
    const QJsonValue operator[](const char* key) const {
        return Get()[QString(key)];
    }

private:
    nlohmann::json* target;
};

inline QJsonValue::QJsonValue(const QJsonValueRef& r) : QJsonValue(r.Get()) {}

class QJsonArray {
public:
    QJsonArray() : value(nlohmann::json::array()) {}
    QJsonArray(std::initializer_list<QJsonValue> list) : QJsonArray() {
        for (const auto& v : list) {
            value.push_back(v.Json());
        }
    }
    static QJsonArray FromJson(nlohmann::json j) {
        QJsonArray a;
        if (j.is_array()) {
            a.value = std::move(j);
        }
        return a;
    }
    const nlohmann::json& Json() const {
        return value;
    }

    qsizetype size() const {
        return static_cast<qsizetype>(value.size());
    }
    qsizetype count() const {
        return size();
    }
    bool isEmpty() const {
        return value.empty();
    }
    QJsonValue at(qsizetype i) const {
        return i >= 0 && i < size() ? QJsonValue::FromJson(value[static_cast<std::size_t>(i)])
                                    : QJsonValue(QJsonValue::Undefined);
    }
    QJsonValue operator[](qsizetype i) const {
        return at(i);
    }
    QJsonValueRef operator[](qsizetype i) {
        return QJsonValueRef{&value[static_cast<std::size_t>(i)]};
    }
    QJsonValue first() const {
        return at(0);
    }
    QJsonValue last() const {
        return at(size() - 1);
    }
    void append(const QJsonValue& v) {
        value.push_back(v.Json());
    }
    void push_back(const QJsonValue& v) {
        append(v);
    }
    void prepend(const QJsonValue& v) {
        value.insert(value.begin(), v.Json());
    }
    void insert(qsizetype i, const QJsonValue& v) {
        value.insert(value.begin() + i, v.Json());
    }
    void removeAt(qsizetype i) {
        value.erase(static_cast<std::size_t>(i));
    }
    void removeFirst() {
        removeAt(0);
    }
    void removeLast() {
        removeAt(size() - 1);
    }
    void replace(qsizetype i, const QJsonValue& v) {
        value[static_cast<std::size_t>(i)] = v.Json();
    }
    bool contains(const QJsonValue& v) const {
        return std::find(value.begin(), value.end(), v.Json()) != value.end();
    }
    QJsonArray& operator<<(const QJsonValue& v) {
        append(v);
        return *this;
    }

    class const_iterator {
    public:
        using iterator_category = std::random_access_iterator_tag;
        using value_type = QJsonValue;
        using difference_type = std::ptrdiff_t;
        using pointer = void;
        using reference = QJsonValue;
        const_iterator(const nlohmann::json* array, std::size_t index)
            : array{array}, index{index} {}
        QJsonValue operator*() const {
            return QJsonValue::FromJson((*array)[index]);
        }
        const_iterator& operator++() {
            ++index;
            return *this;
        }
        const_iterator operator++(int) {
            auto old = *this;
            ++index;
            return old;
        }
        const_iterator& operator--() {
            --index;
            return *this;
        }
        const_iterator operator+(difference_type n) const {
            return {array, index + n};
        }
        difference_type operator-(const const_iterator& o) const {
            return static_cast<difference_type>(index) - static_cast<difference_type>(o.index);
        }
        bool operator==(const const_iterator& o) const {
            return index == o.index;
        }

    private:
        const nlohmann::json* array;
        std::size_t index;
    };
    class iterator {
    public:
        using iterator_category = std::random_access_iterator_tag;
        using value_type = QJsonValue;
        using difference_type = std::ptrdiff_t;
        using pointer = void;
        using reference = QJsonValueRef;
        iterator(nlohmann::json* array, std::size_t index) : array{array}, index{index} {}
        QJsonValueRef operator*() const {
            return QJsonValueRef{&(*array)[index]};
        }
        iterator& operator++() {
            ++index;
            return *this;
        }
        iterator operator++(int) {
            auto old = *this;
            ++index;
            return old;
        }
        iterator& operator--() {
            --index;
            return *this;
        }
        iterator operator+(difference_type n) const {
            return {array, index + n};
        }
        difference_type operator-(const iterator& o) const {
            return static_cast<difference_type>(index) - static_cast<difference_type>(o.index);
        }
        bool operator==(const iterator& o) const {
            return index == o.index;
        }

    private:
        nlohmann::json* array;
        std::size_t index;
    };
    const_iterator begin() const {
        return {&value, 0};
    }
    const_iterator end() const {
        return {&value, value.size()};
    }
    const_iterator cbegin() const {
        return begin();
    }
    const_iterator cend() const {
        return end();
    }
    iterator begin() {
        return {&value, 0};
    }
    iterator end() {
        return {&value, value.size()};
    }

    friend bool operator==(const QJsonArray& a, const QJsonArray& b) {
        return a.value == b.value;
    }

private:
    nlohmann::json value;
};

class QJsonObject {
public:
    QJsonObject() : json_(nlohmann::json::object()) {}
    QJsonObject(std::initializer_list<std::pair<QString, QJsonValue>> list) : QJsonObject() {
        for (const auto& [k, v] : list) {
            json_[k.str()] = v.Json();
        }
    }
    static QJsonObject FromJson(nlohmann::json j) {
        QJsonObject o;
        if (j.is_object()) {
            o.json_ = std::move(j);
        }
        return o;
    }
    const nlohmann::json& Json() const {
        return json_;
    }

    qsizetype size() const {
        return static_cast<qsizetype>(json_.size());
    }
    qsizetype count() const {
        return size();
    }
    qsizetype length() const {
        return size();
    }
    bool isEmpty() const {
        return json_.empty();
    }
    bool contains(const QString& key) const {
        return json_.contains(key.str());
    }
    QJsonValue value_of(const QString& key) const {
        const auto it = json_.find(key.str());
        return it == json_.end() ? QJsonValue(QJsonValue::Undefined) : QJsonValue::FromJson(*it);
    }
    QJsonValue value(const QString& key) const {
        return value_of(key);
    }
    QJsonValue value(const char* key) const {
        return value_of(QString(key));
    }
    QJsonValue operator[](const QString& key) const {
        return value_of(key);
    }
    QJsonValue operator[](const char* key) const {
        return value_of(QString(key));
    }
    QJsonValueRef operator[](const QString& key) {
        return QJsonValueRef{&json_[key.str()]};
    }
    QJsonValueRef operator[](const char* key) {
        return QJsonValueRef{&json_[std::string(key)]};
    }
    void insert(const QString& key, const QJsonValue& v) {
        json_[key.str()] = v.Json();
    }
    void remove(const QString& key) {
        json_.erase(key.str());
    }
    QJsonValue take(const QString& key) {
        auto v = value_of(key);
        remove(key);
        return v;
    }
    QStringList keys() const;

    class const_iterator {
    public:
        using inner = nlohmann::json::const_iterator;
        explicit const_iterator(inner it) : it{it} {}
        QString key() const {
            return QString::fromStdString(it.key());
        }
        QJsonValue value() const {
            return QJsonValue::FromJson(it.value());
        }
        QJsonValue operator*() const {
            return value();
        }
        const_iterator& operator++() {
            ++it;
            return *this;
        }
        const_iterator operator++(int) {
            auto old = *this;
            ++it;
            return old;
        }
        bool operator==(const const_iterator& o) const {
            return it == o.it;
        }

    private:
        inner it;
    };
    class iterator {
    public:
        using inner = nlohmann::json::iterator;
        explicit iterator(inner it) : it{it} {}
        QString key() const {
            return QString::fromStdString(it.key());
        }
        QJsonValueRef value() const {
            return QJsonValueRef{&it.value()};
        }
        QJsonValueRef operator*() const {
            return value();
        }
        iterator& operator++() {
            ++it;
            return *this;
        }
        iterator operator++(int) {
            auto old = *this;
            ++it;
            return old;
        }
        bool operator==(const iterator& o) const {
            return it == o.it;
        }

    private:
        inner it;
    };
    const_iterator begin() const {
        return const_iterator{json_.cbegin()};
    }
    const_iterator end() const {
        return const_iterator{json_.cend()};
    }
    const_iterator constBegin() const {
        return begin();
    }
    const_iterator constEnd() const {
        return end();
    }
    iterator begin() {
        return iterator{json_.begin()};
    }
    iterator end() {
        return iterator{json_.end()};
    }
    const_iterator find(const QString& key) const {
        return const_iterator{json_.find(key.str())};
    }
    iterator find(const QString& key) {
        return iterator{json_.find(key.str())};
    }
    const_iterator constFind(const QString& key) const {
        return find(key);
    }

    friend bool operator==(const QJsonObject& a, const QJsonObject& b) {
        return a.json_ == b.json_;
    }

private:
    nlohmann::json json_;
};

inline QJsonValue::QJsonValue(const QJsonArray& a) : value(a.Json()) {}
inline QJsonValue::QJsonValue(const QJsonObject& o) : value(o.Json()) {}
inline QJsonArray QJsonValue::toArray() const {
    return QJsonArray::FromJson(isArray() ? value : nlohmann::json::array());
}
inline QJsonArray QJsonValue::toArray(const QJsonArray& fallback) const {
    return isArray() ? QJsonArray::FromJson(value) : fallback;
}
inline QJsonObject QJsonValue::toObject() const {
    return QJsonObject::FromJson(isObject() ? value : nlohmann::json::object());
}
inline QJsonObject QJsonValue::toObject(const QJsonObject& fallback) const {
    return isObject() ? QJsonObject::FromJson(value) : fallback;
}
inline QJsonArray QJsonValueRef::toArray() const {
    return Get().toArray();
}
inline QJsonObject QJsonValueRef::toObject() const {
    return Get().toObject();
}

struct QJsonParseError {
    enum ParseError { NoError = 0, UnterminatedObject, MissingNameSeparator, UnterminatedArray,
                      MissingValueSeparator, IllegalValue, TerminationByNumber, IllegalNumber,
                      IllegalEscapeSequence, IllegalUTF8String, UnterminatedString,
                      MissingObject, DeepNesting, DocumentTooLarge, GarbageAtEnd };
    int offset{};
    ParseError error{NoError};
    QString errorString() const {
        return message;
    }
    QString message;
};

class QJsonDocument {
public:
    enum JsonFormat { Indented, Compact };
    QJsonDocument() = default;
    explicit QJsonDocument(const QJsonObject& o) : value(o.Json()) {}
    explicit QJsonDocument(const QJsonArray& a) : value(a.Json()) {}

    static QJsonDocument fromJson(const QByteArray& json, QJsonParseError* error = nullptr);
    QByteArray toJson(JsonFormat format = Indented) const;

    bool isNull() const {
        return value.is_null();
    }
    bool isEmpty() const {
        return value.is_null();
    }
    bool isObject() const {
        return value.is_object();
    }
    bool isArray() const {
        return value.is_array();
    }
    QJsonObject object() const {
        return QJsonObject::FromJson(value);
    }
    QJsonArray array() const {
        return QJsonArray::FromJson(value);
    }
    void setObject(const QJsonObject& o) {
        value = o.Json();
    }
    void setArray(const QJsonArray& a) {
        value = a.Json();
    }
    const QJsonValue operator[](const QString& key) const {
        return QJsonValue::FromJson(value)[key];
    }

private:
    nlohmann::json value;
};

// Files

class QIODevice {
public:
    enum OpenModeFlag : unsigned {
        NotOpen = 0x0,
        ReadOnly = 0x1,
        WriteOnly = 0x2,
        ReadWrite = ReadOnly | WriteOnly,
        Append = 0x4,
        Truncate = 0x8,
        Text = 0x10,
        Unbuffered = 0x20,
        NewOnly = 0x40,
        ExistingOnly = 0x80,
    };
    using OpenMode = unsigned;
};
constexpr unsigned operator|(QIODevice::OpenModeFlag a, QIODevice::OpenModeFlag b) {
    return static_cast<unsigned>(a) | static_cast<unsigned>(b);
}

class QFileDevice : public QIODevice {
public:
    enum FileError { NoError = 0, ReadError, WriteError, FatalError, ResourceError, OpenError,
                     AbortError, TimeOutError, UnspecifiedError, RemoveError, RenameError,
                     PositionError, ResizeError, PermissionsError, CopyError };
};

class QFile : public QFileDevice {
public:
    QFile() = default;
    explicit QFile(const QString& name) : name{name} {}
    ~QFile();
    QFile(const QFile&) = delete;
    QFile& operator=(const QFile&) = delete;

    void setFileName(const QString& n) {
        close();
        name = n;
    }
    QString fileName() const {
        return name;
    }

    bool open(OpenMode mode);
    bool isOpen() const {
        return handle != nullptr;
    }
    bool isReadable() const {
        return handle && (mode & ReadOnly);
    }
    bool isWritable() const {
        return handle && (mode & WriteOnly);
    }
    void close();
    bool flush();

    QByteArray readAll();
    QByteArray read(qint64 max_size);
    qint64 read(char* data, qint64 max_size);
    QByteArray readLine(qint64 max_size = 0);
    qint64 write(const QByteArray& data) {
        return write(data.constData(), data.size());
    }
    qint64 write(const char* data, qint64 size);
    qint64 write(const char* data);
    bool seek(qint64 pos);
    qint64 pos() const;
    bool atEnd() const;
    qint64 size() const;
    bool resize(qint64 size);

    bool exists() const {
        return exists(name);
    }
    bool remove();
    bool rename(const QString& new_name);
    bool copy(const QString& new_name) {
        return copy(name, new_name);
    }

    static bool exists(const QString& name);
    static bool remove(const QString& name);
    static bool rename(const QString& old_name, const QString& new_name);
    static bool copy(const QString& old_name, const QString& new_name);

    QString errorString() const {
        return error_string;
    }
    FileError error() const {
        return error_code;
    }
    void unsetError() {
        error_code = NoError;
        error_string.clear();
    }

protected:
    void SetError(FileError code, const QString& what);

    QString name;
    std::FILE* handle{};
    OpenMode mode{};
    FileError error_code{NoError};
    QString error_string;
};

/// Writes to a sibling temporary file and replaces the destination on commit().
class QSaveFile : public QFileDevice {
public:
    explicit QSaveFile(const QString& name) : name{name} {}
    ~QSaveFile();
    QSaveFile(const QSaveFile&) = delete;
    QSaveFile& operator=(const QSaveFile&) = delete;

    void setFileName(const QString& n) {
        name = n;
    }
    QString fileName() const {
        return name;
    }
    void setDirectWriteFallback(bool) {}
    bool directWriteFallback() const {
        return false;
    }

    bool open(OpenMode mode);
    bool isOpen() const {
        return temp.isOpen();
    }
    qint64 write(const QByteArray& data) {
        return Track(temp.write(data), data.size());
    }
    qint64 write(const char* data, qint64 size) {
        return Track(temp.write(data, size), size);
    }
    qint64 write(const char* data);
    bool flush() {
        return temp.flush();
    }
    bool commit();
    void cancelWriting() {
        failed = true;
    }
    QString errorString() const {
        return error_string;
    }
    FileError error() const {
        return failed ? WriteError : NoError;
    }

private:
    qint64 Track(qint64 written, qint64 expected) {
        if (written != expected) {
            failed = true;
            error_string = temp.errorString();
        }
        return written;
    }

    QString name;
    QString temp_name;
    QFile temp;
    bool failed{};
    QString error_string;
};

class QFileInfo;
class QDateTime;

class QDir {
public:
    enum Filter : int {
        Dirs = 0x001,
        Files = 0x002,
        Drives = 0x004,
        NoSymLinks = 0x008,
        AllEntries = Dirs | Files | Drives,
        TypeMask = 0x00f,
        Readable = 0x010,
        Writable = 0x020,
        Executable = 0x040,
        Modified = 0x080,
        Hidden = 0x100,
        System = 0x200,
        AllDirs = 0x400,
        CaseSensitive = 0x800,
        NoDot = 0x2000,
        NoDotDot = 0x4000,
        NoDotAndDotDot = NoDot | NoDotDot,
        NoFilter = -1,
    };
    using Filters = int;
    enum SortFlag : int {
        Name = 0x00,
        Time = 0x01,
        Size = 0x02,
        Unsorted = 0x03,
        SortByMask = 0x03,
        DirsFirst = 0x04,
        Reversed = 0x08,
        IgnoreCase = 0x10,
        DirsLast = 0x20,
        LocaleAware = 0x40,
        Type = 0x80,
        NoSort = -1,
    };
    using SortFlags = int;

    QDir() : dir_path{"."} {}
    QDir(const QString& path) : dir_path{path.isEmpty() ? QString(".") : path} {}
    QDir(const char* path) : QDir(QString(path)) {}

    QString path() const {
        return dir_path;
    }
    void setPath(const QString& p) {
        dir_path = p.isEmpty() ? QString(".") : p;
    }
    QString absolutePath() const;
    QString canonicalPath() const;
    QString dirName() const;
    QString filePath(const QString& name) const;
    QString absoluteFilePath(const QString& name) const;
    QString relativeFilePath(const QString& name) const;

    bool exists() const;
    bool exists(const QString& name) const;
    bool isReadable() const;
    bool isEmpty() const;
    bool mkdir(const QString& name) const;
    bool mkpath(const QString& name) const;
    bool rmdir(const QString& name) const;
    bool rmpath(const QString& name) const;
    bool remove(const QString& name) const;
    bool rename(const QString& old_name, const QString& new_name) const;
    bool removeRecursively();
    bool cd(const QString& name);
    bool cdUp() {
        return cd("..");
    }

    QStringList entryList(Filters filters = NoFilter, SortFlags sort = NoSort) const {
        return entryList({}, filters, sort);
    }
    QStringList entryList(const QStringList& name_filters, Filters filters = NoFilter,
                          SortFlags sort = NoSort) const;
    QList<QFileInfo> entryInfoList(Filters filters = NoFilter, SortFlags sort = NoSort) const;
    QList<QFileInfo> entryInfoList(const QStringList& name_filters, Filters filters = NoFilter,
                                   SortFlags sort = NoSort) const;

    static QString homePath();
    static QString currentPath();
    static QString tempPath();
    static QString rootPath() {
        return "/";
    }
    static QDir current() {
        return QDir(currentPath());
    }
    static QDir home() {
        return QDir(homePath());
    }
    static QDir temp() {
        return QDir(tempPath());
    }
    static QString cleanPath(const QString& path);
    static QString fromNativeSeparators(const QString& path);
    static QString toNativeSeparators(const QString& path) {
        return path;
    }
    static QChar separator() {
        return QChar('/');
    }
    static bool isAbsolutePath(const QString& path);
    static bool isRelativePath(const QString& path) {
        return !isAbsolutePath(path);
    }
    static bool match(const QString& filter, const QString& name);
    static bool match(const QStringList& filters, const QString& name);

    friend bool operator==(const QDir& a, const QDir& b) {
        return cleanPath(a.absolutePath()) == cleanPath(b.absolutePath());
    }

private:
    QString dir_path;
};
constexpr int operator|(QDir::Filter a, QDir::Filter b) {
    return static_cast<int>(a) | static_cast<int>(b);
}
constexpr int operator|(QDir::SortFlag a, QDir::SortFlag b) {
    return static_cast<int>(a) | static_cast<int>(b);
}

class QDateTime {
public:
    QDateTime() = default;
    static QDateTime currentDateTime();
    static QDateTime currentDateTimeUtc();
    static qint64 currentMSecsSinceEpoch();
    static qint64 currentSecsSinceEpoch() {
        return currentMSecsSinceEpoch() / 1000;
    }
    static QDateTime fromMSecsSinceEpoch(qint64 msecs, bool utc = false) {
        QDateTime d;
        d.msecs = msecs;
        d.utc = utc;
        d.valid = true;
        return d;
    }
    bool isValid() const {
        return valid;
    }
    qint64 toMSecsSinceEpoch() const {
        return msecs;
    }
    qint64 toSecsSinceEpoch() const {
        return msecs / 1000;
    }
    QDateTime toUTC() const {
        auto d = *this;
        d.utc = true;
        return d;
    }
    QDateTime addSecs(qint64 s) const {
        auto d = *this;
        d.msecs += s * 1000;
        return d;
    }
    QDateTime addMSecs(qint64 ms) const {
        auto d = *this;
        d.msecs += ms;
        return d;
    }
    qint64 msecsTo(const QDateTime& o) const {
        return o.msecs - msecs;
    }
    qint64 secsTo(const QDateTime& o) const {
        return (o.msecs - msecs) / 1000;
    }
    QString toString(const QString& format) const;
    QString toString(Qt::DateFormat format = Qt::TextDate) const;
    friend auto operator<=>(const QDateTime& a, const QDateTime& b) {
        return a.msecs <=> b.msecs;
    }
    friend bool operator==(const QDateTime& a, const QDateTime& b) {
        return a.msecs == b.msecs;
    }

private:
    qint64 msecs{};
    bool utc{};
    bool valid{};
};

class QFileInfo {
public:
    QFileInfo() = default;
    QFileInfo(const QString& file) : file{file} {}
    QFileInfo(const char* file) : file{file} {}
    QFileInfo(const QDir& dir, const QString& file) : file{dir.filePath(file)} {}
    QFileInfo(const QFile& f) : file{f.fileName()} {}

    void setFile(const QString& f) {
        file = f;
    }
    bool exists() const {
        return exists(file);
    }
    static bool exists(const QString& file);
    bool isFile() const;
    bool isDir() const;
    bool isSymLink() const;
    bool isSymbolicLink() const {
        return isSymLink();
    }
    bool isReadable() const;
    bool isWritable() const;
    bool isExecutable() const;
    bool isHidden() const {
        return fileName().startsWith('.');
    }
    bool isAbsolute() const {
        return QDir::isAbsolutePath(file);
    }
    bool isRelative() const {
        return !isAbsolute();
    }
    qint64 size() const;
    QDateTime lastModified() const;

    QString filePath() const {
        return file;
    }
    QString fileName() const;
    QString baseName() const;
    QString completeBaseName() const;
    QString suffix() const;
    QString completeSuffix() const;
    QString path() const;
    QString absolutePath() const;
    QString absoluteFilePath() const;
    QString canonicalFilePath() const;
    QString canonicalPath() const;
    QString symLinkTarget() const;
    QDir dir() const {
        return QDir(path());
    }
    QDir absoluteDir() const {
        return QDir(absolutePath());
    }
    void refresh() {}

    friend bool operator==(const QFileInfo& a, const QFileInfo& b) {
        return a.absoluteFilePath() == b.absoluteFilePath();
    }

private:
    QString file;
};

class QDirIterator {
public:
    enum IteratorFlag : int { NoIteratorFlags = 0x0, FollowSymlinks = 0x1, Subdirectories = 0x2 };
    using IteratorFlags = IteratorFlag;

    QDirIterator(const QString& path, IteratorFlags flags = NoIteratorFlags)
        : QDirIterator(path, QStringList{}, QDir::NoFilter, flags) {}
    QDirIterator(const QString& path, QDir::Filters filters,
                 IteratorFlags flags = NoIteratorFlags)
        : QDirIterator(path, QStringList{}, filters, flags) {}
    QDirIterator(const QString& path, const QStringList& name_filters,
                 QDir::Filters filters = QDir::NoFilter, IteratorFlags flags = NoIteratorFlags);
    QDirIterator(const QDir& dir, IteratorFlags flags = NoIteratorFlags)
        : QDirIterator(dir.path(), QStringList{}, QDir::NoFilter, flags) {}

    bool hasNext() const {
        return index < entries.size();
    }
    QString next() {
        current = entries[index++];
        return current;
    }
    QFileInfo nextFileInfo() {
        return QFileInfo(next());
    }
    QString filePath() const {
        return current;
    }
    QString fileName() const {
        return QFileInfo(current).fileName();
    }
    QFileInfo fileInfo() const {
        return QFileInfo(current);
    }
    QString path() const {
        return root;
    }

private:
    QString root;
    QString current;
    std::vector<QString> entries;
    std::size_t index{};
};

constexpr QDirIterator::IteratorFlag operator|(QDirIterator::IteratorFlag a,
                                              QDirIterator::IteratorFlag b) {
    return static_cast<QDirIterator::IteratorFlag>(static_cast<int>(a) | static_cast<int>(b));
}

class QTemporaryDir {
public:
    QTemporaryDir();
    explicit QTemporaryDir(const QString& template_path);
    ~QTemporaryDir();
    QTemporaryDir(const QTemporaryDir&) = delete;
    QTemporaryDir& operator=(const QTemporaryDir&) = delete;

    bool isValid() const {
        return valid;
    }
    QString path() const {
        return dir_path;
    }
    QString filePath(const QString& name) const {
        return dir_path + "/" + name;
    }
    bool autoRemove() const {
        return auto_remove;
    }
    void setAutoRemove(bool b) {
        auto_remove = b;
    }
    bool remove();
    QString errorString() const {
        return valid ? QString{} : QString("Could not create temporary directory");
    }

private:
    QString dir_path;
    bool valid{};
    bool auto_remove{true};
};

class QLockFile {
public:
    explicit QLockFile(const QString& name) : name{name} {}
    ~QLockFile() {
        unlock();
    }
    QLockFile(const QLockFile&) = delete;
    QLockFile& operator=(const QLockFile&) = delete;
    bool tryLock(int timeout_ms = 0);
    bool lock() {
        return tryLock(-1);
    }
    void unlock();
    bool isLocked() const {
        return locked;
    }
    void setStaleLockTime(int) {}

private:
    QString name;
    bool locked{};
};

class QCryptographicHash {
public:
    enum Algorithm { Sha256 = 4 };
    explicit QCryptographicHash(Algorithm method);
    ~QCryptographicHash();
    void addData(QByteArrayView data);
    void addData(const char* data, qsizetype length) {
        addData(QByteArrayView(data, length));
    }
    void reset();
    QByteArray result() const;
    static QByteArray hash(QByteArrayView data, Algorithm method);
    static int hashLength(Algorithm) {
        return 32;
    }

private:
    struct State;
    std::unique_ptr<State> state;
};

class QUuid {
public:
    enum StringFormat { WithBraces = 0, WithoutBraces = 1, Id128 = 3 };
    QUuid() = default;
    explicit QUuid(const QString& text);
    explicit QUuid(const char* text) : QUuid(QString(text)) {}
    static QUuid createUuid();
    static QUuid fromRfc4122(QByteArrayView bytes);
    bool isNull() const;
    QString toString(StringFormat format = WithBraces) const;
    QByteArray toRfc4122() const {
        return QByteArray{reinterpret_cast<const char*>(data.data()),
                          static_cast<qsizetype>(data.size())};
    }
    friend bool operator==(const QUuid& a, const QUuid& b) {
        return a.data == b.data;
    }

private:
    std::array<std::uint8_t, 16> data{};
};

class QRegularExpressionMatch {
public:
    bool hasMatch() const {
        return matched;
    }
    QString captured(int n = 0) const {
        return n >= 0 && n < static_cast<int>(groups.size()) ? groups[n] : QString{};
    }

private:
    friend class QRegularExpression;
    bool matched{};
    std::vector<QString> groups;
};

class QRegularExpression {
public:
    QRegularExpression() = default;
    explicit QRegularExpression(const QString& pattern) : pattern_text{pattern} {}
    QRegularExpression(const char* pattern) : pattern_text{pattern} {}
    QString pattern() const {
        return pattern_text;
    }
    bool isValid() const;
    QRegularExpressionMatch match(const QString& subject) const;

private:
    QString pattern_text;
};

/// Big-endian serialization compatible with QDataStream for the integer and raw-byte operations.
class QDataStream {
public:
    enum Version { Qt_6_0 = 20 };
    enum Status { Ok, ReadPastEnd, ReadCorruptData, WriteFailed };
    enum ByteOrder { BigEndian, LittleEndian };

    explicit QDataStream(const QByteArray& bytes) : input{bytes} {}
    QDataStream(QByteArray* bytes, QIODevice::OpenMode) : output{bytes} {}

    void setVersion(int) {}
    int version() const {
        return Qt_6_0;
    }
    void setByteOrder(ByteOrder order) {
        byte_order = order;
    }
    Status status() const {
        return stream_status;
    }
    bool atEnd() const {
        return output || position >= static_cast<std::size_t>(input.size());
    }

    int readRawData(char* data, int length);
    int writeRawData(const char* data, int length);
    int skipRawData(int length);

    QDataStream& operator>>(quint8& v) {
        return Read(v);
    }
    QDataStream& operator>>(qint8& v) {
        return Read(v);
    }
    QDataStream& operator>>(quint16& v) {
        return Read(v);
    }
    QDataStream& operator>>(qint16& v) {
        return Read(v);
    }
    QDataStream& operator>>(quint32& v) {
        return Read(v);
    }
    QDataStream& operator>>(qint32& v) {
        return Read(v);
    }
    QDataStream& operator>>(quint64& v) {
        return Read(v);
    }
    QDataStream& operator>>(qint64& v) {
        return Read(v);
    }
    QDataStream& operator>>(bool& v) {
        quint8 b{};
        Read(b);
        v = b != 0;
        return *this;
    }
    QDataStream& operator<<(quint8 v) {
        return Write(v);
    }
    QDataStream& operator<<(qint8 v) {
        return Write(v);
    }
    QDataStream& operator<<(quint16 v) {
        return Write(v);
    }
    QDataStream& operator<<(qint16 v) {
        return Write(v);
    }
    QDataStream& operator<<(quint32 v) {
        return Write(v);
    }
    QDataStream& operator<<(qint32 v) {
        return Write(v);
    }
    QDataStream& operator<<(quint64 v) {
        return Write(v);
    }
    QDataStream& operator<<(qint64 v) {
        return Write(v);
    }
    QDataStream& operator<<(bool v) {
        return Write(static_cast<quint8>(v));
    }

private:
    template <class T>
    QDataStream& Read(T& v) {
        unsigned char raw[sizeof(T)];
        if (readRawData(reinterpret_cast<char*>(raw), sizeof(T)) != static_cast<int>(sizeof(T))) {
            v = 0;
            return *this;
        }
        std::make_unsigned_t<T> u = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            const std::size_t at = byte_order == BigEndian ? i : sizeof(T) - 1 - i;
            u = static_cast<std::make_unsigned_t<T>>((u << 8) | raw[at]);
        }
        v = static_cast<T>(u);
        return *this;
    }
    template <class T>
    QDataStream& Write(T v) {
        unsigned char raw[sizeof(T)];
        auto u = static_cast<std::make_unsigned_t<T>>(v);
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            const std::size_t at = byte_order == BigEndian ? sizeof(T) - 1 - i : i;
            raw[at] = static_cast<unsigned char>(u & 0xff);
            u = static_cast<std::make_unsigned_t<T>>(u >> 8);
        }
        writeRawData(reinterpret_cast<const char*>(raw), sizeof(T));
        return *this;
    }

    QByteArray input;
    QByteArray* output{};
    std::size_t position{};
    Status stream_status{Ok};
    ByteOrder byte_order{BigEndian};
};

template <class T>
T qFromLittleEndian(const void* src) {
    const auto* p = static_cast<const unsigned char*>(src);
    std::make_unsigned_t<T> v = 0;
    for (std::size_t i = sizeof(T); i-- > 0;) {
        v = static_cast<std::make_unsigned_t<T>>((v << 8) | p[i]);
    }
    return static_cast<T>(v);
}
template <class T>
T qFromBigEndian(const void* src) {
    const auto* p = static_cast<const unsigned char*>(src);
    std::make_unsigned_t<T> v = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        v = static_cast<std::make_unsigned_t<T>>((v << 8) | p[i]);
    }
    return static_cast<T>(v);
}
template <class T>
void qToLittleEndian(T value, void* dest) {
    auto* p = static_cast<unsigned char*>(dest);
    auto v = static_cast<std::make_unsigned_t<T>>(value);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        p[i] = static_cast<unsigned char>(v & 0xff);
        v = static_cast<std::make_unsigned_t<T>>(v >> 8);
    }
}
template <class T>
void qToBigEndian(T value, void* dest) {
    auto* p = static_cast<unsigned char*>(dest);
    auto v = static_cast<std::make_unsigned_t<T>>(value);
    for (std::size_t i = sizeof(T); i-- > 0;) {
        p[i] = static_cast<unsigned char>(v & 0xff);
        v = static_cast<std::make_unsigned_t<T>>(v >> 8);
    }
}

template <class T>
constexpr const T& qBound(const T& lo, const T& v, const T& hi) {
    return std::max(lo, std::min(v, hi));
}
template <class T>
constexpr const T& qMin(const T& a, const T& b) {
    return std::min(a, b);
}
template <class T>
constexpr const T& qMax(const T& a, const T& b) {
    return std::max(a, b);
}
template <class T>
constexpr T qAbs(const T& v) {
    return v < T{} ? -v : v;
}
inline int qRound(double d) {
    return d >= 0.0 ? static_cast<int>(d + 0.5) : static_cast<int>(d - 0.5);
}
inline bool qFuzzyCompare(double a, double b) {
    return std::abs(a - b) * 1000000000000. <= std::min(std::abs(a), std::abs(b));
}
inline QByteArray qgetenv(const char* name) {
    const char* v = std::getenv(name);
    return v ? QByteArray(v) : QByteArray{};
}
inline QString qEnvironmentVariable(const char* name) {
    return QString::fromUtf8(qgetenv(name));
}
inline bool qEnvironmentVariableIsSet(const char* name) {
    return std::getenv(name) != nullptr;
}
