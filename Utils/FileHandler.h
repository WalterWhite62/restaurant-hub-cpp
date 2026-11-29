#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdio>
#include <direct.h>
#include "../Managers/MenuManager.h"

namespace FileHandler {

    inline void ensureDataDir() {
        _mkdir("data");   // does nothing if the folder already exists
    }

    // the '|' character separates fields, so it must not appear inside one
    inline std::string clean(std::string text) {
        for (char& c : text) {
            if (c == '|' || c == '\n' || c == '\r') c = ' ';
        }
        return text;
    }

    // ---------- menu ----------

    // saved format:
    //   RESTAURANTHUB_MENU 1
    //   <next id>
    //   id|name|category|price      (one line per item)
    inline bool saveMenu(MenuManager& menu) {
        ensureDataDir();
        const std::string finalName = "data/menu.dat";
        const std::string tempName = "data/menu.dat.tmp";

        {
            std::ofstream out(tempName.c_str());
            if (!out) return false;
            out << "RESTAURANTHUB_MENU 1\n";
            out << menu.nextIdValue() << "\n";
            out << std::fixed << std::setprecision(2);
            for (const MenuItem& item : menu.allItems()) {
                out << item.id << '|' << clean(item.name) << '|'
                    << clean(item.category) << '|' << item.price << '\n';
            }
            if (!out) return false;
        }   // the file is closed here, so everything is written

        std::remove(finalName.c_str());                         // Windows will not rename over an existing file
        return std::rename(tempName.c_str(), finalName.c_str()) == 0;
    }

    // returns false if there is no valid menu file (for example on the first run)
    inline bool loadMenu(MenuManager& menu, int& skippedLines) {
        skippedLines = 0;
        std::ifstream in("data/menu.dat");
        if (!in) return false;

        std::string header;
        std::getline(in, header);
        if (header != "RESTAURANTHUB_MENU 1") return false;

        std::string line;
        if (!std::getline(in, line)) return false;
        int nextId = 0;
        try { nextId = std::stoi(line); }
        catch (...) { return false; }

        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::stringstream fields(line);
            std::string idText, name, category, priceText;
            if (!std::getline(fields, idText, '|') ||
                !std::getline(fields, name, '|') ||
                !std::getline(fields, category, '|') ||
                !std::getline(fields, priceText)) {
                skippedLines++;
                continue;
            }
            try {
                int id = std::stoi(idText);
                double price = std::stod(priceText);
                if (id < 1 || price <= 0 || name.empty() || menu.getItem(id) != nullptr) {
                    skippedLines++;
                    continue;
                }
                menu.loadItem(MenuItem(id, name, category, price));
            }
            catch (...) {
                skippedLines++;   // a damaged line should not stop the rest from loading
            }
        }
        menu.reserveIds(nextId);
        return true;
    }
}