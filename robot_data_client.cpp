#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <vector>
#include <random>
#include <chrono>
#include <iomanip>
#include <thread>

class RobotDataClient
{
private:
    int client_socket;
    struct sockaddr_in server_addr;
    std::string server_ip;
    int server_port;
    std::random_device rd;
    std::mt19937 gen;

public:
    RobotDataClient(const std::string &ip, int port) : server_ip(ip), server_port(port), gen(rd())
    {
        client_socket = socket(AF_INET, SOCK_STREAM, 0);
        if (client_socket == -1)
        {
            throw std::runtime_error("소켓 생성 실패");
        }

        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);

        if (inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr) <= 0)
        {
            close(client_socket);
            throw std::runtime_error("잘못된 IP 주소");
        }
    }

    ~RobotDataClient()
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

        std::cout << "로봇 데이터 서버에 연결되었습니다: " << server_ip << ":" << server_port << std::endl;
        return true;
    }

    // 바이너리 데이터에서 double 값 쓰기 (Little Endian)
    void writeDoubleLE(std::vector<uint8_t> &data, size_t &offset, double value)
    {
        memcpy(&data[offset], &value, sizeof(double));
        offset += sizeof(double);
    }

    // 샘플 로봇 데이터 생성 (TypeScript 버전과 동일한 구조)
    std::vector<uint8_t> generateRobotData()
    {
        std::vector<uint8_t> data(193); // 총 193 bytes
        size_t offset = 0;

        // AliveCount (1 byte)
        static uint8_t aliveCounter = 0;
        data[offset] = ++aliveCounter;
        offset += 1;

        // 랜덤 값 생성을 위한 분포
        std::uniform_real_distribution<double> pos_dist(-5000.0, 5000.0);     // 위치 (mm)
        std::uniform_real_distribution<double> angle_dist(-3.14159, 3.14159); // 각도 (rad)
        std::uniform_real_distribution<double> vel_dist(-500.0, 500.0);       // 속도 (mm/s)
        std::uniform_real_distribution<double> ang_vel_dist(-2.0, 2.0);       // 각속도 (rad/s)

        // 모바일 베이스의 글로벌 위치 (3 * 8 = 24 bytes)
        writeDoubleLE(data, offset, pos_dist(gen)); // Global_x (mm)
        writeDoubleLE(data, offset, pos_dist(gen)); // Global_y (mm)
        writeDoubleLE(data, offset, 0.0);           // Global_z (mm) - 보통 0

        // 글로벌 방위 (3 * 8 = 24 bytes)
        writeDoubleLE(data, offset, 0.0);             // Global_rx (rad) - 보통 0
        writeDoubleLE(data, offset, 0.0);             // Global_ry (rad) - 보통 0
        writeDoubleLE(data, offset, angle_dist(gen)); // Global_rz (rad)

        // 베이스 좌표 기준 속도 (3 * 8 = 24 bytes)
        writeDoubleLE(data, offset, vel_dist(gen)); // vx (mm/s)
        writeDoubleLE(data, offset, vel_dist(gen)); // vy (mm/s)
        writeDoubleLE(data, offset, 0.0);           // vz (mm/s) - 보통 0

        // 베이스 좌표 기준 회전 속도 (3 * 8 = 24 bytes)
        writeDoubleLE(data, offset, 0.0);               // rvx (rad/s) - 보통 0
        writeDoubleLE(data, offset, 0.0);               // rvy (rad/s) - 보통 0
        writeDoubleLE(data, offset, ang_vel_dist(gen)); // rvz (rad/s)

        // 매니퓰레이터 관절 위치 (6 * 8 = 48 bytes)
        for (int i = 0; i < 6; i++)
        {
            writeDoubleLE(data, offset, angle_dist(gen)); // j1~j6 (rad)
        }

        // 매니퓰레이터 관절 속도 (6 * 8 = 48 bytes)
        for (int i = 0; i < 6; i++)
        {
            writeDoubleLE(data, offset, ang_vel_dist(gen)); // j1v~j6v (rad/s)
        }

        return data;
    }

    bool send_robot_data()
    {
        auto robotData = generateRobotData();

        std::cout << "로봇 데이터 전송 중... (" << robotData.size() << " bytes)" << std::endl;
        ssize_t bytes_sent = send(client_socket, robotData.data(), robotData.size(), 0);

        if (bytes_sent < 0)
        {
            std::cerr << "로봇 데이터 전송 실패" << std::endl;
            return false;
        }

        std::cout << "로봇 데이터 전송 완료: " << bytes_sent << " bytes" << std::endl;
        return true;
    }

    std::string receive_response()
    {
        char buffer[2048];
        memset(buffer, 0, sizeof(buffer));

        ssize_t bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received <= 0)
        {
            return "";
        }

        return std::string(buffer, bytes_received);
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
    std::string server_ip = "127.0.0.1";
    int server_port = 8080;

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
        RobotDataClient client(server_ip, server_port);

        if (!client.connect_to_server())
        {
            return 1;
        }

        std::cout << "\n로봇 데이터 클라이언트 시작" << std::endl;
        std::cout << "명령어:" << std::endl;
        std::cout << "  'robot' - 로봇 데이터 전송" << std::endl;
        std::cout << "  'auto'  - 자동으로 0.1초마다 로봇 데이터 전송" << std::endl;
        std::cout << "  'quit'  - 종료" << std::endl;
        std::cout << "  기타    - 텍스트 메시지 전송" << std::endl;

        std::string input;
        bool autoMode = false;
        auto lastSendTime = std::chrono::steady_clock::now();

        while (true)
        {
            if (autoMode)
            {
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastSendTime);

                if (elapsed.count() >= 100) // 100ms = 0.1초
                {
                    if (client.send_robot_data())
                    {
                        std::string response = client.receive_response();
                        if (!response.empty())
                        {
                            std::cout << "[AUTO] 서버 응답: " << response << std::endl;
                        }
                    }
                    lastSendTime = now;
                }

                // 논블로킹 입력 확인을 위한 간단한 방법
                std::this_thread::sleep_for(std::chrono::milliseconds(10)); // 10ms 대기
                continue;
            }

            std::cout << "\n> ";
            if (!std::getline(std::cin, input))
            {
                break;
            }

            if (input == "quit")
            {
                break;
            }
            else if (input == "robot")
            {
                if (client.send_robot_data())
                {
                    std::string response = client.receive_response();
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
            else if (input == "auto")
            {
                autoMode = true;
                lastSendTime = std::chrono::steady_clock::now();
                std::cout << "자동 모드 시작 (0.1초마다 로봇 데이터 전송)" << std::endl;
            }
            else if (input == "stop")
            {
                autoMode = false;
                std::cout << "자동 모드 중지" << std::endl;
            }
            else
            {
                if (client.send_message(input))
                {
                    std::string response = client.receive_response();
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
    }
    catch (const std::exception &e)
    {
        std::cerr << "오류: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
