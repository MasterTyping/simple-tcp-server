#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

class TCPClient
{
private:
    int client_socket;
    struct sockaddr_in server_addr;
    std::string server_ip;
    int server_port;

public:
    TCPClient(const std::string &ip, int port) : server_ip(ip), server_port(port)
    {
        // 소켓 생성
        client_socket = socket(AF_INET, SOCK_STREAM, 0);
        if (client_socket == -1)
        {
            throw std::runtime_error("소켓 생성 실패");
        }

        // 서버 주소 설정
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);

        if (inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr) <= 0)
        {
            close(client_socket);
            throw std::runtime_error("잘못된 IP 주소");
        }
    }

    ~TCPClient()
    {
        disconnect();
    }

    bool connect_to_server()
    {
        if (connect(client_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
        {
            std::cerr << "서버 연결 실패: " << server_ip << ":" << server_port << std::endl;
            return false;
        }

        std::cout << "서버에 연결되었습니다: " << server_ip << ":" << server_port << std::endl;
        return true;
    }

    bool send_message(const std::string &message)
    {
        ssize_t bytes_sent = send(client_socket, message.c_str(), message.length(), 0);
        if (bytes_sent < 0)
        {
            std::cerr << "메시지 전송 실패" << std::endl;
            return false;
        }
        return true;
    }

    std::string receive_message()
    {
        char buffer[1024];
        memset(buffer, 0, sizeof(buffer));

        ssize_t bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received <= 0)
        {
            return "";
        }

        return std::string(buffer, bytes_received);
    }

    void disconnect()
    {
        if (client_socket != -1)
        {
            close(client_socket);
            client_socket = -1;
        }
    }
};

int main(int argc, char *argv[])
{
    std::string server_ip = "127.0.0.1"; // 기본 IP
    int server_port = 8080;              // 기본 포트

    if (argc > 1)
    {
        server_ip = argv[1];
    }
    if (argc > 2)
    {
        server_port = std::stoi(argv[2]);
    }

    try
    {
        TCPClient client(server_ip, server_port);

        if (!client.connect_to_server())
        {
            return 1;
        }

        std::cout << "메시지를 입력하세요 (종료하려면 'quit' 입력):" << std::endl;

        std::string message;
        while (std::getline(std::cin, message))
        {
            if (message == "quit")
            {
                break;
            }

            if (client.send_message(message))
            {
                std::string response = client.receive_message();
                if (!response.empty())
                {
                    std::cout << "서버 응답: " << response << std::endl;
                }
                else
                {
                    std::cout << "서버와의 연결이 끊어졌습니다." << std::endl;
                    break;
                }
            }
        }
    }
    catch (const std::exception &e)
    {
        std::cerr << "오류: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
