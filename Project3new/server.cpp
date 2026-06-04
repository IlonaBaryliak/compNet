#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <vector>
#include <string>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

const int DISCOVERY_PORT = 8888;
const int CHAT_PORT = 9999;

vector<SOCKET> clients;
CRITICAL_SECTION clients_cs;

DWORD WINAPI handle_client(LPVOID lpParam) {
    SOCKET client_socket = (SOCKET)lpParam; //TCP - сокет
    char buffer[2048];

    while (true) {
        int bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received <= 0) {
            cout << "Client has disconnected.\n";
            closesocket(client_socket);

            EnterCriticalSection(&clients_cs);
            clients.erase(remove(clients.begin(), clients.end(), client_socket), clients.end());
            LeaveCriticalSection(&clients_cs);
            break;
        }

        buffer[bytes_received] = '\0';
        cout << buffer << "\n";

        EnterCriticalSection(&clients_cs);
        for (SOCKET out_sock : clients) {
            if (out_sock != client_socket) {
                send(out_sock, buffer, bytes_received, 0);
            }
        }
        LeaveCriticalSection(&clients_cs);
    }
    return 0;
}

DWORD WINAPI discovery_thread(LPVOID lpParam) {
    SOCKET udp_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(DISCOVERY_PORT);

    bind(udp_sock, (sockaddr*)&server_addr, sizeof(server_addr));// UDP - сокет
    cout << "[UDP] The server is waiting for requests for port " << DISCOVERY_PORT << "...\n";

    char buffer[256];
    sockaddr_in client_addr{};
    int client_len = sizeof(client_addr);

    while (true) {
        int bytes = recvfrom(udp_sock, buffer, sizeof(buffer) - 1, 0, (sockaddr*)&client_addr, &client_len);
        if (bytes > 0) {
            buffer[bytes] = '\0';
            if (strcmp(buffer, "DISCOVER_SERVER") == 0) {
                const char* reply = "SERVER_READY";
                sendto(udp_sock, reply, strlen(reply), 0, (sockaddr*)&client_addr, client_len);
                cout << "[UDP] Discovery request received. Reply sent\n";
            }
        }
    }
    return 0;
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);

    InitializeCriticalSection(&clients_cs);

    HANDLE hUdpThread = CreateThread(NULL, 0, discovery_thread, NULL, 0, NULL);
    CloseHandle(hUdpThread);

    SOCKET server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(CHAT_PORT);

    bind(server_socket, (sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_socket, SOMAXCONN);

    cout << "[TCP]  Forum server launched. Customers waiting for port " << CHAT_PORT << "...\n";

    while (true) {
        sockaddr_in client_addr{};
        int client_len = sizeof(client_addr);
        SOCKET client_socket = accept(server_socket, (sockaddr*)&client_addr, &client_len); //TCP - сокет

        if (client_socket != INVALID_SOCKET) {
            cout << "New client has joined the forum!\n";

            EnterCriticalSection(&clients_cs);
            clients.push_back(client_socket);
            LeaveCriticalSection(&clients_cs);

            HANDLE hClientThread = CreateThread(NULL, 0, handle_client, (LPVOID)client_socket, 0, NULL);
            CloseHandle(hClientThread);
        }
    }

    closesocket(server_socket);
    WSACleanup();
    DeleteCriticalSection(&clients_cs);
    return 0;
}