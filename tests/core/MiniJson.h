// Testlar uchun kichik JSON o'quvchi. Faqat HistoryCases.json kabi oddiy
// fayllar uchun: obyekt, massiv, matn, son, true/false/null.
// Tashqi kutubxona talab qilinmaydi.
#pragma once

#include <cctype>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace minijson {

struct Value {
    enum class Turi { Null, Bool, Son, Matn, Massiv, Obyekt } turi = Turi::Null;
    bool b = false;
    double son = 0;
    std::string matn;
    std::vector<Value> massiv;
    std::map<std::string, Value> obyekt;

    bool isNull() const { return turi == Turi::Null; }
    const Value& operator[](const std::string& kalit) const
    {
        auto it = obyekt.find(kalit);
        if (it == obyekt.end()) {
            throw std::runtime_error("JSON kaliti topilmadi: " + kalit);
        }
        return it->second;
    }
};

class Parser {
public:
    explicit Parser(const std::string& s) : s_(s) {}

    Value parse()
    {
        Value v = qiymat();
        bosh();
        if (i_ != s_.size()) {
            xato("ortiqcha belgi");
        }
        return v;
    }

private:
    [[noreturn]] void xato(const std::string& m)
    {
        throw std::runtime_error("JSON xatosi (" + std::to_string(i_) + "): " + m);
    }
    void bosh()
    {
        while (i_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[i_]))) {
            ++i_;
        }
    }
    bool kut(char c)
    {
        bosh();
        if (i_ < s_.size() && s_[i_] == c) {
            ++i_;
            return true;
        }
        return false;
    }
    Value qiymat()
    {
        bosh();
        if (i_ >= s_.size()) {
            xato("kutilmagan oxir");
        }
        const char c = s_[i_];
        if (c == '{') {
            return obyekt();
        }
        if (c == '[') {
            return massiv();
        }
        if (c == '"') {
            Value v;
            v.turi = Value::Turi::Matn;
            v.matn = matn();
            return v;
        }
        if (s_.compare(i_, 4, "true") == 0) {
            i_ += 4;
            Value v;
            v.turi = Value::Turi::Bool;
            v.b = true;
            return v;
        }
        if (s_.compare(i_, 5, "false") == 0) {
            i_ += 5;
            Value v;
            v.turi = Value::Turi::Bool;
            return v;
        }
        if (s_.compare(i_, 4, "null") == 0) {
            i_ += 4;
            return Value{};
        }
        return sonOqi();
    }
    Value obyekt()
    {
        Value v;
        v.turi = Value::Turi::Obyekt;
        ++i_;
        if (kut('}')) {
            return v;
        }
        do {
            bosh();
            std::string k = matn();
            if (!kut(':')) {
                xato("':' kutilgandi");
            }
            v.obyekt[k] = qiymat();
        } while (kut(','));
        if (!kut('}')) {
            xato("'}' kutilgandi");
        }
        return v;
    }
    Value massiv()
    {
        Value v;
        v.turi = Value::Turi::Massiv;
        ++i_;
        if (kut(']')) {
            return v;
        }
        do {
            v.massiv.push_back(qiymat());
        } while (kut(','));
        if (!kut(']')) {
            xato("']' kutilgandi");
        }
        return v;
    }
    std::string matn()
    {
        if (i_ >= s_.size() || s_[i_] != '"') {
            xato("matn kutilgandi");
        }
        ++i_;
        std::string r;
        while (i_ < s_.size() && s_[i_] != '"') {
            char c = s_[i_++];
            if (c == '\\') {
                if (i_ >= s_.size()) {
                    xato("noto'g'ri escape");
                }
                const char e = s_[i_++];
                switch (e) {
                case 'n': r += '\n'; break;
                case 't': r += '\t'; break;
                case 'r': r += '\r'; break;
                case 'b': r += '\b'; break;
                case 'f': r += '\f'; break;
                case 'u': {
                    // Testlarimizda faqat ASCII \u uchraydi; boshqasini UTF-8 ga o'giramiz.
                    if (i_ + 4 > s_.size()) {
                        xato("qisqa \\u");
                    }
                    const unsigned kod = static_cast<unsigned>(std::stoul(s_.substr(i_, 4), nullptr, 16));
                    i_ += 4;
                    if (kod < 0x80) {
                        r += static_cast<char>(kod);
                    } else if (kod < 0x800) {
                        r += static_cast<char>(0xC0 | (kod >> 6));
                        r += static_cast<char>(0x80 | (kod & 0x3F));
                    } else {
                        r += static_cast<char>(0xE0 | (kod >> 12));
                        r += static_cast<char>(0x80 | ((kod >> 6) & 0x3F));
                        r += static_cast<char>(0x80 | (kod & 0x3F));
                    }
                    break;
                }
                default: r += e; break;
                }
            } else {
                r += c;
            }
        }
        if (i_ >= s_.size()) {
            xato("matn yopilmagan");
        }
        ++i_;
        return r;
    }
    Value sonOqi()
    {
        const std::size_t bosh = i_;
        while (i_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[i_])) || s_[i_] == '-'
                                  || s_[i_] == '+' || s_[i_] == '.' || s_[i_] == 'e' || s_[i_] == 'E')) {
            ++i_;
        }
        if (bosh == i_) {
            xato("noma'lum qiymat");
        }
        Value v;
        v.turi = Value::Turi::Son;
        v.son = std::stod(s_.substr(bosh, i_ - bosh));
        return v;
    }

    const std::string& s_;
    std::size_t i_ = 0;
};

inline Value parse(const std::string& s)
{
    return Parser(s).parse();
}

} // namespace minijson
