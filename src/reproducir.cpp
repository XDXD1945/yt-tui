#include "reproducir.hpp"

#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace {

pid_t mpv = -1;

std::string rutaSocket() {
    return "/tmp/yt-tui-" + std::to_string(getpid()) + ".sock";
}

// Lanza un programa sin pasar por la shell. La salida va a fdSalida o a /dev/null.
pid_t lanzar(std::vector<std::string> args, int fdSalida = -1) {
    std::vector<char*> argv;
    for (auto& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);

    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    if (fdSalida >= 0)
        posix_spawn_file_actions_adddup2(&fa, fdSalida, 1);
    else
        posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);

    pid_t pid = -1;
    if (posix_spawnp(&pid, argv[0], &fa, nullptr, argv.data(), environ) != 0)
        pid = -1;
    posix_spawn_file_actions_destroy(&fa);
    return pid;
}

}  // namespace

std::vector<Cancion> buscar(const std::string& consulta) {
    std::vector<Cancion> lista;
    int fd[2];
    if (pipe2(fd, O_CLOEXEC) != 0) return lista;

    pid_t pid = lanzar({"yt-dlp", "ytsearch15:" + consulta, "--flat-playlist",
                        "--print", "%(id)s\t%(title)s"}, fd[1]);
    close(fd[1]);

    std::string salida;
    char buf[4096];
    for (ssize_t n; (n = read(fd[0], buf, sizeof buf)) > 0;) salida.append(buf, n);
    close(fd[0]);
    if (pid > 0) waitpid(pid, nullptr, 0);

    size_t ini = 0, fin;
    while ((fin = salida.find('\n', ini)) != std::string::npos) {
        std::string linea = salida.substr(ini, fin - ini);
        ini = fin + 1;
        size_t tab = linea.find('\t');
        if (tab != std::string::npos)
            lista.push_back({linea.substr(tab + 1), linea.substr(0, tab)});
    }
    return lista;
}

bool reproducir(const std::string& id) {
    detener();
    mpv = lanzar({"mpv", "--no-video", "--no-terminal", "--ytdl-format=bestaudio/best",
                  "--input-ipc-server=" + rutaSocket(),
                  "https://www.youtube.com/watch?v=" + id});
    return mpv > 0;
}

void comandoMpv(const std::string& json) {
    int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (s < 0) return;
    sockaddr_un dir{};
    dir.sun_family = AF_UNIX;
    rutaSocket().copy(dir.sun_path, sizeof(dir.sun_path) - 1);
    if (connect(s, reinterpret_cast<sockaddr*>(&dir), sizeof dir) == 0) {
        std::string msg = json + "\n";
        send(s, msg.data(), msg.size(), MSG_NOSIGNAL);
    }
    close(s);
}

bool sonando() {
    return mpv > 0;
}

bool terminoConError() {
    int estado = 0;
    if (mpv <= 0 || waitpid(mpv, &estado, WNOHANG) != mpv) return false;
    mpv = -1;
    return WIFEXITED(estado) && WEXITSTATUS(estado) != 0;
}

void detener() {
    if (mpv > 0) {
        kill(mpv, SIGTERM);
        waitpid(mpv, nullptr, 0);
        mpv = -1;
    }
    unlink(rutaSocket().c_str());
}
