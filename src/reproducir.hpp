#pragma once
#include <string>
#include <vector>

struct Cancion {
    std::string titulo;
    std::string id;
};

std::vector<Cancion> buscar(const std::string& consulta);  // bloquea: usar en un hilo
bool reproducir(const std::string& id);
void comandoMpv(const std::string& json);
bool sonando();
bool terminoConError();  // true una sola vez si mpv falló
void detener();
