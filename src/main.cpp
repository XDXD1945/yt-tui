#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "datos.hpp"
#include "reproducir.hpp"

using namespace ftxui;

int main() {
    auto screen = ScreenInteractive::Fullscreen();

    std::string consulta, actual, mensaje = "Escribe algo y pulsa Enter";
    Datos datos;
    std::vector<Cancion> canciones;
    std::vector<std::string> titulos, tEscuchados;
    std::vector<std::string> pestanas{"Resultados", "Escuchados"};
    int pestana = 0, sel = 0, selHist = 0;
    Cancion sonandoAhora;
    bool ocupado = false, reintentado = false;
    std::thread hilo;
    Component menu, menuHist;

    auto refrescar = [&] {
        titulos.clear();
        tEscuchados.clear();
        for (auto& c : canciones) titulos.push_back(c.titulo);
        for (auto& c : datos.historial) tEscuchados.push_back(c.titulo);
    };
    refrescar();

    auto tocar = [&](const Cancion& c) {
        sonandoAhora = c;
        if (!reproducir(c.id)) {
            mensaje = "No se pudo ejecutar mpv";
            return;
        }
        datos.escuchada(c);
        refrescar();
        mensaje = "Cargando audio...";
    };

    // Ejecuta yt-dlp en otro hilo y entrega el resultado en el hilo de la interfaz.
    auto enSegundoPlano = [&](std::string q, auto alTerminar) {
        if (hilo.joinable()) hilo.join();
        ocupado = true;
        hilo = std::thread([&, q, alTerminar] {
            auto res = buscar(q);
            screen.Post([&, res, alTerminar] {
                ocupado = false;
                alTerminar(res);
            });
            screen.PostEvent(Event::Custom);
        });
    };

    auto mostrar = [&](const std::vector<Cancion>& res) {
        canciones = res;
        sel = 0;
        pestana = 0;
        refrescar();
        mensaje = res.empty() ? "Sin resultados (revisa yt-dlp y tu conexión)"
                              : "Enter para reproducir";
        if (!res.empty()) menu->TakeFocus();
    };

    InputOption opInput;
    opInput.multiline = false;
    opInput.on_enter = [&] {
        if (ocupado || consulta.empty()) return;
        auto guardada = datos.enCache(consulta);
        if (!guardada.empty()) {
            mostrar(guardada);
            mensaje = "Resultados desde la caché";
            return;
        }
        mensaje = "Buscando...";
        enSegundoPlano(consulta, [&, q = consulta](const std::vector<Cancion>& res) {
            datos.guardarBusqueda(q, res);
            mostrar(res);
        });
    };
    auto input = Input(&consulta, "Buscar canción o artista...", opInput);

    MenuOption opMenu;
    opMenu.on_enter = [&] {
        if (canciones.empty()) return;
        reintentado = false;
        tocar(canciones[sel]);
    };
    menu = Menu(&titulos, &sel, opMenu);

    MenuOption opHist;
    opHist.on_enter = [&] {
        if (datos.historial.empty()) return;
        reintentado = false;
        Cancion c = datos.historial[selHist];  // copia: el historial se reordena
        selHist = 0;
        tocar(c);
    };
    menuHist = Menu(&tEscuchados, &selHist, opHist);

    // Si un id falla, se vuelve a consultar una sola vez por el título.
    auto revisar = [&] {
        if (!terminoConError()) return;
        if (reintentado || ocupado) {
            mensaje = "No se pudo reproducir";
            return;
        }
        reintentado = true;
        mensaje = "El id falló, consultando de nuevo...";
        enSegundoPlano(sonandoAhora.titulo,
                       [&, vieja = sonandoAhora](const std::vector<Cancion>& res) {
            if (sonandoAhora.id != vieja.id || sonando()) return;  // ya elegiste otra
            if (res.empty()) {
                mensaje = "No se pudo reproducir";
                return;
            }
            Cancion nueva = res.front();
            for (auto& r : res)
                if (r.titulo == vieja.titulo) { nueva = r; break; }
            datos.reemplazar(vieja.id, nueva);
            for (auto& c : canciones)
                if (c.id == vieja.id) c = nueva;
            tocar(nueva);
        });
    };

    auto selector = Toggle(&pestanas, &pestana);
    auto listas = Container::Tab({menu, menuHist}, &pestana);
    auto contenedor = Container::Vertical({input, selector, listas});

    auto vista = Renderer(contenedor, [&] {
        return vbox({
            text(" YT-TUI ") | bold | center,
            hbox({text(" 🔍 "), input->Render() | flex}) | border,
            selector->Render(),
            listas->Render() | vscroll_indicator | frame | flex | border,
            text(sonando() ? "♪ " + sonandoAhora.titulo : "Nada sonando") | bold,
            text(mensaje),
            text("Tab: cambiar zona · En la lista: Espacio pausa, ←/→ 10s, s detener, q salir") | dim,
        });
    });

    // Los atajos solo valen en la lista, para poder escribir en el buscador.
    auto app = CatchEvent(vista, [&](Event e) {
        if (e == Event::Custom) { revisar(); return true; }
        if (!menu->Focused() && !menuHist->Focused()) return false;
        if (e == Event::Character(' ')) comandoMpv(R"({"command":["cycle","pause"]})");
        else if (e == Event::ArrowLeft) comandoMpv(R"({"command":["seek",-10]})");
        else if (e == Event::ArrowRight) comandoMpv(R"({"command":["seek",10]})");
        else if (e == Event::Character('s')) detener();
        else if (e == Event::Character('q')) screen.Exit();
        else return false;
        return true;
    });

    // Cada medio segundo se comprueba si mpv falló.
    std::atomic<bool> fin{false};
    std::thread reloj([&] {
        while (!fin) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            screen.PostEvent(Event::Custom);
        }
    });

    screen.Loop(app);
    fin = true;
    reloj.join();
    if (hilo.joinable()) hilo.join();
    detener();
}
