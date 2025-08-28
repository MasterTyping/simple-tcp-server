#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <vector>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <random>
#include <mutex>
#include <algorithm>

// 로봇 데이터 구조체 정의
struct Position3D
{
    double x, y, z;
};

struct Orientation3D
{
    double rx, ry, rz;
};

struct Velocity3D
{
    double vx, vy, vz;
};

struct AngularVelocity3D
{
    double rvx, rvy, rvz;
};

struct MobileBase
{
    Position3D globalPosition;
    Orientation3D globalOrientation;
    Velocity3D velocity;
    AngularVelocity3D angularVelocity;
};

struct Manipulator
{
    std::vector<double> jointRotations;  // 6개 관절 위치 (rad)
    std::vector<double> jointVelocities; // 6개 관절 속도 (rad/s)
};

struct RobotData
{
    std::string type;
    uint64_t timestamp;
    uint8_t aliveCount;
    MobileBase mobileBase;
    Manipulator manipulator;
    double maxCRI;
};

class TCPServer
{
private:
    int server_socket;
    struct sockaddr_in server_addr;
    int port;
    bool running;
    std::vector<std::thread> client_threads;
    std::random_device rd;
    std::mt19937 gen;
    std::uniform_real_distribution<double> cri_dist;
    std::vector<int> connected_clients;
    std::mutex clients_mutex;
    std::thread periodic_sender_thread;

public:
    TCPServer(int port) : port(port), running(false), gen(rd()), cri_dist(0.1, 1.1)
    {
        // 소켓 생성
        server_socket = socket(AF_INET, SOCK_STREAM, 0);
        if (server_socket == -1)
        {
            throw std::runtime_error("소켓 생성 실패");
        }

        // 소켓 옵션 설정 (재사용 가능하도록)
        int opt = 1;
        if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
        {
            close(server_socket);
            throw std::runtime_error("소켓 옵션 설정 실패");
        }

        // 서버 주소 설정
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = INADDR_ANY;
        server_addr.sin_port = htons(port);
    }

    ~TCPServer()
    {
        stop();
    }

    void start()
    {
        // 소켓을 주소에 바인딩
        if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
        {
            close(server_socket);
            throw std::runtime_error("소켓 바인딩 실패");
        }

        // 연결 대기 시작
        if (listen(server_socket, 5) < 0)
        {
            close(server_socket);
            throw std::runtime_error("소켓 리스닝 실패");
        }

        running = true;
        std::cout << "TCP 서버가 포트 " << port << "에서 시작되었습니다." << std::endl;

        // 주기적 데이터 전송 스레드 시작
        periodic_sender_thread = std::thread(&TCPServer::periodic_data_sender, this);

        // 클라이언트 연결 수락 루프
        while (running)
        {
            struct sockaddr_in client_addr;
            socklen_t client_len = sizeof(client_addr);

            int client_socket = accept(server_socket, (struct sockaddr *)&client_addr, &client_len);
            if (client_socket < 0)
            {
                if (running)
                {
                    std::cerr << "클라이언트 연결 수락 실패" << std::endl;
                }
                continue;
            }

            std::cout << "새로운 클라이언트 연결: " << inet_ntoa(client_addr.sin_addr)
                      << ":" << ntohs(client_addr.sin_port) << std::endl;

            // 새 스레드에서 클라이언트 처리
            client_threads.emplace_back(&TCPServer::handle_client, this, client_socket);
        }
    }

    void stop()
    {
        if (running)
        {
            running = false;
            close(server_socket);

            // 주기적 전송 스레드 종료 대기
            if (periodic_sender_thread.joinable())
            {
                periodic_sender_thread.join();
            }

            // 모든 클라이언트 스레드 종료 대기
            for (auto &thread : client_threads)
            {
                if (thread.joinable())
                {
                    thread.join();
                }
            }
            client_threads.clear();

            std::cout << "서버가 종료되었습니다." << std::endl;
        }
    }

private:
    // 연결된 클라이언트 관리
    void add_client(int client_socket)
    {
        std::lock_guard<std::mutex> lock(clients_mutex);
        connected_clients.push_back(client_socket);
    }

    void remove_client(int client_socket)
    {
        std::lock_guard<std::mutex> lock(clients_mutex);
        connected_clients.erase(
            std::remove(connected_clients.begin(), connected_clients.end(), client_socket),
            connected_clients.end());
    }

    // 0.1초마다 모든 연결된 클라이언트에게 로봇 데이터 전송
    void periodic_data_sender()
    {
        logServer("주기적 데이터 전송 스레드 시작 (0.1초 간격)");

        while (running)
        {
            auto start_time = std::chrono::steady_clock::now();

            // 로봇 데이터 생성
            auto robotData = generateSampleRobotData();

            // 모든 연결된 클라이언트에게 전송
            {
                std::lock_guard<std::mutex> lock(clients_mutex);
                for (auto it = connected_clients.begin(); it != connected_clients.end();)
                {
                    int client_socket = *it;
                    ssize_t bytes_sent = send(client_socket, robotData.data(), robotData.size(), 0);

                    if (bytes_sent < 0)
                    {
                        // 전송 실패한 클라이언트 제거
                        logServer("클라이언트 " + std::to_string(client_socket) + "에 전송 실패, 연결 제거");
                        it = connected_clients.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }
            }

            // 0.1초(100ms) 대기
            auto end_time = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
            auto sleep_time = std::chrono::milliseconds(16) - elapsed;

            if (sleep_time > std::chrono::milliseconds(0))
            {
                std::this_thread::sleep_for(sleep_time);
            }
        }

        logServer("주기적 데이터 전송 스레드 종료");
    }

    // 로그 출력 함수
    void logServer(const std::string &message)
    {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        std::cout << "[SERVER " << std::put_time(std::localtime(&time_t), "%H:%M:%S") << "] " << message << std::endl;
    }

    void logError(const std::string &message, const std::exception &e)
    {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        std::cerr << "[ERROR " << std::put_time(std::localtime(&time_t), "%H:%M:%S") << "] " << message << " - " << e.what() << std::endl;
    }

    // 바이너리 데이터에서 double 값 읽기 (Little Endian)
    double readDoubleLE(const uint8_t *data, size_t offset)
    {
        double value;
        memcpy(&value, data + offset, sizeof(double));
        return value;
    }

    // 현재 타임스탬프 얻기 (밀리초)
    uint64_t getCurrentTimestamp()
    {
        auto now = std::chrono::system_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch());
        return ms.count();
    }

    // 로봇 데이터 파싱 함수
    RobotData parseRobotData(const uint8_t *data, size_t dataSize, uint64_t receivedAt)
    {
        try
        {
            if (dataSize < 193)
            { // 최소 필요한 데이터 크기: 1 + 24*4 + 48*2 = 193 bytes
                throw std::runtime_error("데이터 크기가 너무 작습니다");
            }

            size_t offset = 0;

            // AliveCount (1 byte)
            uint8_t aliveCount = data[offset];
            offset += 1;

            // 모바일 베이스의 글로벌 위치 (3 * 8 = 24 bytes)
            Position3D globalPosition = {
                readDoubleLE(data, offset),     // Global_x (mm)
                readDoubleLE(data, offset + 8), // Global_y (mm)
                readDoubleLE(data, offset + 16) // Global_z (mm)
            };
            offset += 24;

            // 글로벌 방위 (3 * 8 = 24 bytes)
            Orientation3D globalOrientation = {
                readDoubleLE(data, offset),     // Global_rx (rad)
                readDoubleLE(data, offset + 8), // Global_ry (rad)
                readDoubleLE(data, offset + 16) // Global_rz (rad)
            };
            offset += 24;

            // 베이스 좌표 기준 속도 (3 * 8 = 24 bytes)
            Velocity3D baseVelocity = {
                readDoubleLE(data, offset),     // vx (mm/s)
                readDoubleLE(data, offset + 8), // vy (mm/s)
                readDoubleLE(data, offset + 16) // vz (mm/s)
            };
            offset += 24;

            // 베이스 좌표 기준 회전 속도 (3 * 8 = 24 bytes)
            AngularVelocity3D baseAngularVelocity = {
                readDoubleLE(data, offset),     // rvx (rad/s)
                readDoubleLE(data, offset + 8), // rvy (rad/s)
                readDoubleLE(data, offset + 16) // rvz (rad/s)
            };
            offset += 24;

            // 매니퓰레이터 관절 위치 (6 * 8 = 48 bytes)
            std::vector<double> jointRotations;
            for (int i = 0; i < 6; i++)
            {
                jointRotations.push_back(readDoubleLE(data, offset + i * 8)); // j1~j6 (rad)
            }
            offset += 48;

            // 매니퓰레이터 관절 속도 (6 * 8 = 48 bytes)
            std::vector<double> jointVelocities;
            for (int i = 0; i < 6; i++)
            {
                jointVelocities.push_back(readDoubleLE(data, offset + i * 8)); // j1v~j6v (rad/s)
            }
            offset += 48;

            RobotData parsedData = {
                "robot_data",
                receivedAt,
                aliveCount,
                {globalPosition, globalOrientation, baseVelocity, baseAngularVelocity},
                {jointRotations, jointVelocities},
                cri_dist(gen) // 임의의 CRI 값 (0.1 ~ 1.1)
            };

            // 파싱된 데이터 로그 출력
            std::stringstream ss;
            ss << "파싱된 로봇 데이터: ";
            ss << "AliveCount=" << (int)aliveCount;
            ss << ", Pos=[" << std::fixed << std::setprecision(2)
               << globalPosition.x << "," << globalPosition.y << "," << globalPosition.z << "]";
            ss << ", Orient=["
               << globalOrientation.rx << "," << globalOrientation.ry << "," << globalOrientation.rz << "]";
            ss << ", MaxCRI=" << parsedData.maxCRI;
            logServer(ss.str());

            return parsedData;
        }
        catch (const std::exception &e)
        {
            logError("로봇 데이터 파싱 오류:", e);
            throw;
        }
    }

    // 샘플 로봇 데이터 생성 (테스트용)
    std::vector<uint8_t> generateSampleRobotData()
    {
        std::vector<uint8_t> data(193); // 193 bytes
        size_t offset = 0;

        // AliveCount
        data[offset] = static_cast<uint8_t>(rand() % 256);
        offset += 1;

        // 테스트 데이터 생성 함수
        auto writeDouble = [&](double value)
        {
            memcpy(&data[offset], &value, sizeof(double));
            offset += sizeof(double);
        };

        // 글로벌 위치 (임의 값)
        writeDouble(1000.0 + (rand() % 1000)); // x
        writeDouble(2000.0 + (rand() % 1000)); // y
        writeDouble(0.0);                      // z

        // 글로벌 방위 (임의 값)
        writeDouble(0.0);                           // rx
        writeDouble(0.0);                           // ry
        writeDouble((rand() % 628) / 100.0 - 3.14); // rz (-3.14 ~ 3.14)

        // 베이스 속도
        writeDouble((rand() % 200) - 100); // vx
        writeDouble((rand() % 200) - 100); // vy
        writeDouble(0.0);                  // vz

        // 베이스 각속도
        writeDouble(0.0);                          // rvx
        writeDouble(0.0);                          // rvy
        writeDouble((rand() % 200) / 100.0 - 1.0); // rvz

        // 관절 위치 (6개)
        for (int i = 0; i < 6; i++)
        {
            writeDouble((rand() % 628) / 100.0 - 3.14); // -π ~ π
        }

        // 관절 속도 (6개)
        for (int i = 0; i < 6; i++)
        {
            writeDouble((rand() % 200) / 100.0 - 1.0); // -1 ~ 1 rad/s
        }

        return data;
    }

    void handle_client(int client_socket)
    {
        const size_t BUFFER_SIZE = 2048;
        uint8_t buffer[BUFFER_SIZE];

        logServer("새로운 클라이언트 핸들링 시작");

        // 클라이언트를 연결된 클라이언트 리스트에 추가
        add_client(client_socket);

        while (running)
        {
            memset(buffer, 0, BUFFER_SIZE);

            // 클라이언트로부터 데이터 수신
            ssize_t bytes_received = recv(client_socket, buffer, BUFFER_SIZE, 0);

            if (bytes_received <= 0)
            {
                logServer("클라이언트 연결이 종료되었습니다");
                break;
            }

            uint64_t receivedAt = getCurrentTimestamp();

            // 받은 데이터가 텍스트인지 바이너리인지 확인
            bool isTextData = true;
            for (ssize_t i = 0; i < bytes_received; i++)
            {
                if (buffer[i] == 0 && i < bytes_received - 1)
                {
                    isTextData = false;
                    break;
                }
            }

            if (isTextData && bytes_received < 100)
            {
                // 텍스트 메시지 처리 (기존 Echo 기능)
                std::string message(reinterpret_cast<char *>(buffer), bytes_received);
                logServer("받은 텍스트 메시지: " + message);

                if (message == "GET_ROBOT_DATA" || message.find("robot") != std::string::npos)
                {
                    // 로봇 데이터 요청에 대해 샘플 데이터 전송
                    auto robotData = generateSampleRobotData();
                    send(client_socket, robotData.data(), robotData.size(), 0);
                    logServer("샘플 로봇 데이터를 전송했습니다");
                }
                else
                {
                    // 일반 Echo 응답
                    std::string response = "Echo: " + message;
                    send(client_socket, response.c_str(), response.length(), 0);
                }
            }
            else
            {
                // 바이너리 데이터 처리 (로봇 데이터로 가정)
                try
                {
                    logServer("바이너리 데이터 수신 (" + std::to_string(bytes_received) + " bytes)");

                    if (bytes_received >= 193)
                    {
                        // 로봇 데이터로 파싱 시도
                        RobotData robotData = parseRobotData(buffer, bytes_received, receivedAt);

                        // 파싱 성공 응답 전송
                        std::string response = "로봇 데이터 파싱 성공: AliveCount=" + std::to_string(robotData.aliveCount) +
                                               ", CRI=" + std::to_string(robotData.maxCRI);
                        send(client_socket, response.c_str(), response.length(), 0);

                        // 선택적으로 동일한 데이터를 다시 전송 (Echo)
                        send(client_socket, buffer, bytes_received, 0);
                        logServer("로봇 데이터 Echo 전송 완료");
                    }
                    else
                    {
                        logServer("데이터 크기가 로봇 데이터 형식에 맞지 않습니다");
                        std::string response = "데이터 크기 부족 (최소 193 bytes 필요)";
                        send(client_socket, response.c_str(), response.length(), 0);
                    }
                }
                catch (const std::exception &e)
                {
                    logError("바이너리 데이터 처리 오류", e);
                    std::string response = "데이터 처리 오류: " + std::string(e.what());
                    send(client_socket, response.c_str(), response.length(), 0);
                }
            }
        }

        // 클라이언트를 연결된 클라이언트 리스트에서 제거
        remove_client(client_socket);
        close(client_socket);
        logServer("클라이언트 연결 정리 완료");
    }
};

int main(int argc, char *argv[])
{
    int port = 8080; // 기본 포트

    if (argc > 1)
    {
        port = std::stoi(argv[1]);
    }

    try
    {
        TCPServer server(port);

        // 서버 시작
        std::thread server_thread(&TCPServer::start, &server);

        std::cout << "서버를 종료하려면 'q'를 입력하세요." << std::endl;

        // 사용자 입력 대기
        std::string input;
        while (std::getline(std::cin, input))
        {
            if (input == "q" || input == "quit")
            {
                break;
            }
        }

        server.stop();
        server_thread.join();
    }
    catch (const std::exception &e)
    {
        std::cerr << "오류: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
