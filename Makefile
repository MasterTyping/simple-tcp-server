# Makefile for Simple TCP Server/Client with Robot Data Support

CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra -O2 -pthread
TARGET_SERVER = tcp_server
TARGET_CLIENT = tcp_client
TARGET_ROBOT_CLIENT = robot_data_client
SOURCE_SERVER = tcp_server.cpp
SOURCE_CLIENT = tcp_client.cpp
SOURCE_ROBOT_CLIENT = robot_data_client.cpp

# 기본 타겟
all: $(TARGET_SERVER) $(TARGET_CLIENT) $(TARGET_ROBOT_CLIENT)

# 서버 컴파일
$(TARGET_SERVER): $(SOURCE_SERVER)
	$(CXX) $(CXXFLAGS) -o $(TARGET_SERVER) $(SOURCE_SERVER)

# 클라이언트 컴파일
$(TARGET_CLIENT): $(SOURCE_CLIENT)
	$(CXX) $(CXXFLAGS) -o $(TARGET_CLIENT) $(SOURCE_CLIENT)

# 로봇 데이터 클라이언트 컴파일
$(TARGET_ROBOT_CLIENT): $(SOURCE_ROBOT_CLIENT)
	$(CXX) $(CXXFLAGS) -o $(TARGET_ROBOT_CLIENT) $(SOURCE_ROBOT_CLIENT)

# 개별 컴파일
server: $(TARGET_SERVER)
client: $(TARGET_CLIENT)
robot-client: $(TARGET_ROBOT_CLIENT)

# 서버 실행 (기본 포트 8080)
run-server: $(TARGET_SERVER)
	./$(TARGET_SERVER)

# 서버 실행 (사용자 지정 포트)
run-server-port: $(TARGET_SERVER)
	@read -p "포트 번호를 입력하세요: " port; \
	./$(TARGET_SERVER) $$port

# 클라이언트 실행 (기본: localhost:8080)
run-client: $(TARGET_CLIENT)
	./$(TARGET_CLIENT)

# 로봇 데이터 클라이언트 실행
run-robot-client: $(TARGET_ROBOT_CLIENT)
	./$(TARGET_ROBOT_CLIENT)

# 로봇 데이터 클라이언트 실행 (사용자 지정 IP/포트)
run-robot-client-custom: $(TARGET_ROBOT_CLIENT)
	@read -p "서버 IP를 입력하세요 (기본: 127.0.0.1): " ip; \
	read -p "서버 포트를 입력하세요 (기본: 8080): " port; \
	ip=$${ip:-127.0.0.1}; \
	port=$${port:-8080}; \
	./$(TARGET_ROBOT_CLIENT) $$ip $$port

# 클라이언트 실행 (사용자 지정 IP/포트)
run-client-custom: $(TARGET_CLIENT)
	@read -p "서버 IP를 입력하세요 (기본: 127.0.0.1): " ip; \
	read -p "서버 포트를 입력하세요 (기본: 8080): " port; \
	ip=$${ip:-127.0.0.1}; \
	port=$${port:-8080}; \
	./$(TARGET_CLIENT) $$ip $$port

# 로봇 데이터 테스트 (서버를 백그라운드에서 실행하고 로봇 클라이언트로 테스트)
test-robot: $(TARGET_SERVER) $(TARGET_ROBOT_CLIENT)
	@echo "서버를 백그라운드에서 시작합니다..."
	./$(TARGET_SERVER) 8080 &
	@sleep 2
	@echo "로봇 데이터 클라이언트로 테스트합니다..."
	@echo "robot" | ./$(TARGET_ROBOT_CLIENT) 127.0.0.1 8080
	@sleep 1
	@echo "서버를 종료합니다..."
	@pkill -f "./$(TARGET_SERVER)" || true

# 기본 테스트 (기존)
test: $(TARGET_SERVER) $(TARGET_CLIENT)
	@echo "서버를 백그라운드에서 시작합니다..."
	./$(TARGET_SERVER) 8080 &
	@sleep 2
	@echo "클라이언트로 테스트 메시지를 전송합니다..."
	@echo "Hello, TCP Server!" | ./$(TARGET_CLIENT) 127.0.0.1 8080
	@sleep 1
	@echo "서버를 종료합니다..."
	@pkill -f "./$(TARGET_SERVER)" || true

# 정리
clean:
	rm -f $(TARGET_SERVER) $(TARGET_CLIENT) $(TARGET_ROBOT_CLIENT)

# 전체 재컴파일
rebuild: clean all

# 도움말
help:
	@echo "사용 가능한 명령어:"
	@echo "  make all                  - 서버와 모든 클라이언트 컴파일"
	@echo "  make server               - 서버만 컴파일"
	@echo "  make client               - 기본 클라이언트만 컴파일"
	@echo "  make robot-client         - 로봇 데이터 클라이언트만 컴파일"
	@echo "  make run-server           - 서버 실행 (포트 8080)"
	@echo "  make run-server-port      - 서버 실행 (사용자 지정 포트)"
	@echo "  make run-client           - 기본 클라이언트 실행 (localhost:8080)"
	@echo "  make run-robot-client     - 로봇 데이터 클라이언트 실행"
	@echo "  make run-client-custom    - 기본 클라이언트 실행 (사용자 지정 IP/포트)"
	@echo "  make run-robot-client-custom - 로봇 데이터 클라이언트 실행 (사용자 지정 IP/포트)"
	@echo "  make test                 - 기본 자동 테스트 실행"
	@echo "  make test-robot           - 로봇 데이터 자동 테스트 실행"
	@echo "  make clean                - 컴파일된 파일 삭제"
	@echo "  make rebuild              - 전체 재컴파일"
	@echo "  make help                 - 이 도움말 표시"

.PHONY: all server client robot-client run-server run-server-port run-client run-robot-client run-client-custom run-robot-client-custom test test-robot clean rebuild help
