#pragma once
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "reproducir.hpp"

// Guarda historial.txt y cache.txt en ~/.local/share/yt-tui (campos separados por tab).
class Datos {
public:
    std::vector<Cancion> historial;  // la más reciente primero

    Datos() {
        const char* home = std::getenv("HOME");
        dir = std::string(home ? home : ".") + "/.local/share/yt-tui";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);

        std::ifstream h(dir + "/historial.txt");
        std::string linea, q, id, titulo;
        while (std::getline(h, id, '\t') && std::getline(h, titulo))
            historial.push_back({titulo, id});
        std::ifstream c(dir + "/cache.txt");
        while (std::getline(c, q, '\t') && std::getline(c, id, '\t') && std::getline(c, titulo))
            cache[q].push_back({titulo, id});
    }

    std::vector<Cancion> enCache(const std::string& q) const {
        auto it = cache.find(q);
        return it == cache.end() ? std::vector<Cancion>{} : it->second;
    }

    void guardarBusqueda(const std::string& q, const std::vector<Cancion>& res) {
        if (res.empty() || q.find('\t') != std::string::npos) return;
        cache[q] = res;
        escribirCache();
    }

    void escuchada(const Cancion& c) {
        historial.erase(std::remove_if(historial.begin(), historial.end(),
                        [&](const Cancion& x) { return x.id == c.id; }), historial.end());
        historial.insert(historial.begin(), c);
        escribirHistorial();
    }

    void reemplazar(const std::string& viejo, const Cancion& nueva) {
        for (auto& par : cache)
            for (auto& c : par.second)
                if (c.id == viejo) c = nueva;
        for (auto& c : historial)
            if (c.id == viejo) c = nueva;
        escribirCache();
        escribirHistorial();
    }

private:
    std::string dir;
    std::map<std::string, std::vector<Cancion>> cache;

    void escribirHistorial() const {
        std::ofstream f(dir + "/historial.txt");
        for (auto& c : historial) f << c.id << '\t' << c.titulo << '\n';
    }

    void escribirCache() const {
        std::ofstream f(dir + "/cache.txt");
        for (auto& par : cache)
            for (auto& c : par.second)
                f << par.first << '\t' << c.id << '\t' << c.titulo << '\n';
    }
};
