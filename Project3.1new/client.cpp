#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

const int DISCOVERY_PORT = 8888;
const int CHAT_PORT = 9999;

DWORD WINAPI receive_messages(LPVOID lpParam) {
    SOCKET sock = (SOCKET)lpParam; 
    char buffer[2048];
    while (true) {
        int bytes_received = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received <= 0) {
            cout << "\nConnection to server lost.\n";
            exit(0);
        }
        buffer[bytes_received] = '\0';
        cout << buffer << "\n";
    }
    return 0;
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);

    string username;
    cout << "Enter your username for the forum: ";
    getline(cin, username);
    
    SOCKET udp_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    char broadcast_enable = 1;
    setsockopt(udp_sock, SOL_SOCKET, SO_BROADCAST, &broadcast_enable, sizeof(broadcast_enable));

    DWORD timeout = 5000;
	setsockopt(udp_sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
    
    sockaddr_in broadcast_addr{};
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(DISCOVERY_PORT);
    inet_pton(AF_INET, "255.255.255.255", &broadcast_addr.sin_addr);   

    cout << "Searching for server in local network... \n";
    const char* discover_msg = "DISCOVER_SERVER";
    sendto(udp_sock, discover_msg, strlen(discover_msg), 0, (sockaddr*)&broadcast_addr, sizeof(broadcast_addr));

    sockaddr_in server_addr{};
    int server_len = sizeof(server_addr);
    char buffer[256];

    int bytes = recvfrom(udp_sock, buffer, sizeof(buffer) - 1, 0, (sockaddr*)&server_addr, &server_len);
    if (bytes <= 0) {
        cout << "Server not found. Make sure it is running...\n";
        closesocket(udp_sock);
        WSACleanup();
        return 1;
    }

    buffer[bytes] = '\0';
    char server_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &server_addr.sin_addr, server_ip, INET_ADDRSTRLEN);
    cout << "Server found at IP: " << server_ip << " \n";
    closesocket(udp_sock);

	SOCKET tcp_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    server_addr.sin_port = htons(CHAT_PORT);

    if (connect(tcp_sock, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        cout << "Error connecting to TCP server. \n";
        return 1;
    }

    cout << "Successfully joined! You can now type messages: \n";

    HANDLE hRecvThread = CreateThread(NULL, 0, receive_messages, (LPVOID)tcp_sock, 0, NULL);
    CloseHandle(hRecvThread);

    string user_input;
    while (true) {
        getline(cin, user_input);
        if (!user_input.empty()) {
            string full_message = "[" + username + "]: " + user_input;
            send(tcp_sock, full_message.c_str(), full_message.length(), 0);
        }
    }

    closesocket(tcp_sock);
    WSACleanup();
    return 0;
}