// SiteRules — «Saytni moslash» qoidalarining tekshiruvi. Sof C++ (Qt'siz), yadro sinovlarida
// tekshiriladi. Import qilingan faylga ham, foydalanuvchining o'z tahririga ham bir xil qattiq
// qoidalar qo'llanadi: faqat oldindan ma'lum amallar, faqat oddiy CSS yo'li (teg, #id,
// :nth-of-type), faqat #rrggbb rang va faqat oddiy matn. Skript, HTML yoki URL qabul qilinmaydi.
#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace robin::site {

constexpr int kFormatVersion = 1;
constexpr std::size_t kMaxRulesPerSite = 100;
constexpr std::size_t kMaxSites = 500;
constexpr std::size_t kMaxTemplates = 50;
constexpr std::size_t kMaxTextChars = 280;
constexpr std::size_t kMaxSelectorLen = 1200;
constexpr std::size_t kMaxSelectorParts = 40;

enum class Action { Hide, Color, Highlight, Note, Heading, Divider };

std::optional<Action> parseAction(const std::string& s);   // "hide", "color", ...
const char* actionName(Action a);
bool isBlock(Action a);   // sahifaga yangi blok qo'shadimi (eslatma, sarlavha, ajratgich)

// Element yo'li: «#id» yoki «teg:nth-of-type(n)» bo'laklari « > » bilan, ko'pi bilan 40 bo'lak.
bool validSelector(const std::string& s);
// «#1a2b3c» ko'rinishidagi rang (kichik yoki katta harf).
bool validColor(const std::string& s);
// Domen: harf, raqam, «-» va «.», 253 belgigacha; «www.» olib tashlangan bo'lishi kerak.
bool validDomain(const std::string& s);
// Manzil xostidan saqlash kaliti: kichik harf, boshidagi «www.» olib tashlanadi.
std::string domainKey(const std::string& host);
// Oddiy matn: boshqaruv belgilari olib tashlanadi, bo'shliqlar ixchamlanadi, maxChars belgigacha
// (UTF-8 kod nuqtalari bo'yicha) qisqartiriladi.
std::string cleanText(const std::string& utf8, std::size_t maxChars = kMaxTextChars);

} // namespace robin::site
