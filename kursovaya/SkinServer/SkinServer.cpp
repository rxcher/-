// server.cpp — серверная часть курсовой работы.
// Консольное приложение: хранит SkinModel, выполняет шаги моделирования
// и отдаёт состояние участка клиенту по TCP (текстовый протокол).
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <sstream>
#include <vector>

#include "SkinModel.h"

#pragma comment(lib, "Ws2_32.lib")

// Текущие параметры, чтобы RESET мог их повторить
struct Params {
    int n = 21;
    double p = 0.5;
    int sick = 6;
    int immune = 4;
    bool diag = false;
};

static Params g_params;

// Состояние участка в виде строки:
// первая строка — время, вторая — N*N символов H/I/R
static std::string stateToString(const SkinModel& m) {
    std::ostringstream out;
    out << m.time() << "\n";
    int n = m.size();
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c) {
            switch (m.at(r, c).state) {
            case CellState::Healthy:  out << 'H'; break;
            case CellState::Infected: out << 'I'; break;
            case CellState::Immune:   out << 'R'; break;
            }
        }
    return out.str();
}

// Обработка одной строки-команды.
// Возвращает true, если клиент попросил закрыть соединение.
static bool handleCommand(SkinModel& model, const std::string& line, std::string& response) {
    std::istringstream in(line);
    std::string cmd;
    in >> cmd;

    if (cmd == "PARAMS") {
        int n, sick, immune, diag;
        double p;
        if (!(in >> n >> p >> sick >> immune >> diag)) {
            response = "ERR bad params";
            return false;
        }
        if (!SkinModel::isValidSize(n)) {
            response = "ERR bad size (must be odd 3..101)";
            return false;
        }
        if (p < 0.0 || p > 1.0) {
            response = "ERR bad probability";
            return false;
        }
        if (sick < 1 || sick > 50 || immune < 1 || immune > 50) {
            response = "ERR bad durations";
            return false;
        }
        g_params = { n, p, sick, immune, diag != 0 };
        model.setup(n, p, sick, immune, diag != 0);
        response = "OK";
        return false;
    }

    if (cmd == "STEP") {
        model.step();
        response = "OK " + std::to_string(model.time());
        return false;
    }

    if (cmd == "CLICK") {
        int r, c;
        if (!(in >> r >> c)) {
            response = "ERR bad click";
            return false;
        }
        response = model.infect(r, c) ? "OK" : "ERR cell not healthy";
        return false;
    }

    if (cmd == "STATE") {
        response = stateToString(model);
        return false;
    }

    if (cmd == "COUNTS") {
        Counts k = model.counts();
        std::ostringstream out;
        out << k.healthy << ' ' << k.infected << ' ' << k.immune;
        response = out.str();
        return false;
    }

    if (cmd == "OVER") {
        response = model.isOver() ? "YES" : "NO";
        return false;
    }

    if (cmd == "RESET") {
        model.setup(g_params.n, g_params.p, g_params.sick, g_params.immune, g_params.diag);
        response = "OK";
        return false;
    }

    if (cmd == "QUIT") {
        response = "BYE";
        return true;
    }

    response = "ERR unknown command";
    return false;
}

int main() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSock == INVALID_SOCKET) {
        std::cerr << "socket failed\n";
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   // только локально

    if (bind(listenSock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "bind failed (port 8080 busy?)\n";
        closesocket(listenSock);
        WSACleanup();
        return 1;
    }
    if (listen(listenSock, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "listen failed\n";
        closesocket(listenSock);
        WSACleanup();
        return 1;
    }

    std::cout << "Server listening on 127.0.0.1:8080\n";
    std::cout << "Commands: PARAMS STEP CLICK STATE COUNTS OVER RESET QUIT\n";

    SkinModel model;
    model.setup(g_params.n, g_params.p, g_params.sick, g_params.immune, g_params.diag);

    while (true) {
        sockaddr_in clientAddr{};
        int clientLen = sizeof(clientAddr);
        SOCKET client = accept(listenSock, (sockaddr*)&clientAddr, &clientLen);
        if (client == INVALID_SOCKET) {
            std::cerr << "accept failed\n";
            break;
        }
        std::cout << "Client connected\n";

        std::string buffer;
        char chunk[1024];
        bool quit = false;
        while (!quit) {
            int received = recv(client, chunk, sizeof(chunk), 0);
            if (received <= 0) break;
            buffer.append(chunk, received);

            size_t pos;
            while (!quit && (pos = buffer.find('\n')) != std::string::npos) {
                std::string line = buffer.substr(0, pos);
                buffer.erase(0, pos + 1);

                std::string response;
                quit = handleCommand(model, line, response);
                response.push_back('\n');

                int sent = 0;
                while (sent < (int)response.size()) {
                    int n = send(client, response.c_str() + sent,
                        (int)response.size() - sent, 0);
                    if (n <= 0) { quit = true; break; }
                    sent += n;
                }
            }
        }
        std::cout << "Client disconnected\n";
        closesocket(client);
    }

    closesocket(listenSock);
    WSACleanup();
    return 0;
}