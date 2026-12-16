#include <iostream>
#include <iterator>
#include <list>
#include <string>

class Brauzer {
    // Har bir element bitta tashrif. Bir xil manzil bir necha marta uchrashi mumkin.
    std::list<std::string> sahifalar;
    // Joriy iterator ochiq sahifani ko‘rsatadi. Bo‘sh ro‘yxatda u end() ga teng.
    std::list<std::string>::iterator joriy = sahifalar.end();

public:
    void ochish(const std::string& url) {
        if (!sahifalar.empty()) {
            // Faqat joriy sahifadan keyingi yo‘lni o‘chiramiz. k ta yozuv uchun O(k).
            sahifalar.erase(std::next(joriy), sahifalar.end());
        }

        sahifalar.push_back(url);
        // end() oxirgi elementdan keyin turadi. Undan oldingi element yangi sahifa.
        joriy = std::prev(sahifalar.end());
    }

    bool orqaga() {
        // Bo‘sh ro‘yxatda ham begin() va end() teng. Ikkala holatda ham orqaga yurmaymiz.
        if (joriy == sahifalar.begin()) {
            return false;
        }

        // Bir qadam orqaga yurish O(1) vaqt oladi.
        --joriy;
        return true;
    }

    bool oldinga() {
        // Avval bo‘shlikni tekshiramiz. Shunda end() dan keyingi element so‘ralmaydi.
        if (sahifalar.empty() || std::next(joriy) == sahifalar.end()) {
            return false;
        }

        // Bir qadam oldinga yurish O(1) vaqt oladi.
        ++joriy;
        return true;
    }

    std::string hozir() const {
        if (sahifalar.empty()) {
            return "";
        }

        return *joriy;
    }

    void tarix() const {
        if (sahifalar.empty()) {
            std::cout << "Tarix bo'sh.\n";
            return;
        }

        std::cout << "Tarix:";
        for (auto sahifa = sahifalar.begin(); sahifa != sahifalar.end(); ++sahifa) {
            std::cout << ' ';
            // Manzillar bir xil bo‘lsa ham yulduzcha faqat joriy yozuv oldida chiqadi.
            if (sahifa == joriy) {
                std::cout << '*';
            }
            std::cout << *sahifa;
        }
        std::cout << '\n';
    }
};

int main() {
    Brauzer brauzer;
    std::cout << "Brauzer tarixi\n"
              << "Buyruqlar: ochish <url>, orqaga, oldinga, hozir, tarix, chiqish\n";

    std::string buyruq;
    while (std::cout << "> " && std::getline(std::cin, buyruq)) {
        if (buyruq == "chiqish") {
            break;
        }

        if (buyruq.compare(0, 7, "ochish ") == 0 || buyruq == "ochish") {
            const auto manzilBoshlanishi = buyruq.find_first_not_of(" \t", 6);
            if (manzilBoshlanishi == std::string::npos) {
                std::cout << "Manzil kiriting. Masalan: ochish google.com\n";
                continue;
            }

            const auto manzilOxiri = buyruq.find_last_not_of(" \t");
            const std::string url =
                buyruq.substr(manzilBoshlanishi, manzilOxiri - manzilBoshlanishi + 1);
            brauzer.ochish(url);
            std::cout << "Ochildi: " << brauzer.hozir() << '\n';
        } else if (buyruq == "orqaga") {
            if (brauzer.orqaga()) {
                std::cout << "Orqaga: " << brauzer.hozir() << '\n';
            } else {
                std::cout << "Orqaga o'tish mumkin emas.\n";
            }
        } else if (buyruq == "oldinga") {
            if (brauzer.oldinga()) {
                std::cout << "Oldinga: " << brauzer.hozir() << '\n';
            } else {
                std::cout << "Oldinga o'tish mumkin emas.\n";
            }
        } else if (buyruq == "hozir") {
            const std::string url = brauzer.hozir();
            if (url.empty()) {
                std::cout << "Hozircha sahifa ochilmagan.\n";
            } else {
                std::cout << "Hozir: " << url << '\n';
            }
        } else if (buyruq == "tarix") {
            brauzer.tarix();
        } else {
            std::cout << "Noma'lum buyruq.\n";
        }
    }
}
