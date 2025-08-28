# Simple TCP Server & Client with Robot Data Support

C++로 구현한 TCP 서버와 클라이언트입니다. 기본적인 TCP 소켓 프로그래밍과 함께 **로봇 데이터 패킷 처리** 기능을 지원합니다. 멀티스레드를 사용하여 여러 클라이언트를 동시에 처리할 수 있습니다.

## 특징

- **TCP 서버**: 여러 클라이언트 동시 연결 지원 (멀티스레드)
- **로봇 데이터 처리**: 193바이트 바이너리 로봇 데이터 패킷 파싱
- **Echo 기능**: 텍스트 메시지 및 바이너리 데이터 Echo
- **다중 클라이언트**: 기본 텍스트 클라이언트 + 로봇 데이터 전용 클라이언트
- **실시간 로깅**: 타임스탬프가 포함된 상세한 서버 로그
- **크로스 플랫폼**: Unix/Linux/macOS 환경에서 동작

## 로봇 데이터 구조

서버는 다음과 같은 193바이트 로봇 데이터 패킷을 처리합니다:

```cpp
struct RobotData {
    uint8_t aliveCount;                    // 1 byte - 생존 카운터
    
    // 모바일 베이스 (72 bytes)
    Position3D globalPosition;             // 24 bytes - 글로벌 위치 (x,y,z mm)
    Orientation3D globalOrientation;       // 24 bytes - 글로벌 방위 (rx,ry,rz rad)
    Velocity3D velocity;                   // 24 bytes - 속도 (vx,vy,vz mm/s)
    AngularVelocity3D angularVelocity;     // 24 bytes - 각속도 (rvx,rvy,rvz rad/s)
    
    // 매니퓰레이터 (96 bytes)
    vector<double> jointRotations;         // 48 bytes - 6개 관절 위치 (rad)
    vector<double> jointVelocities;        // 48 bytes - 6개 관절 속도 (rad/s)
    
    double maxCRI;                         // 계산된 CRI 값
    uint64_t timestamp;                    // 수신 시간
};
```

## 파일 구조

```text
simple-tcp/
├── tcp_server.cpp          # TCP 서버 구현 (로봇 데이터 지원)
├── tcp_client.cpp          # 기본 TCP 클라이언트 구현
├── robot_data_client.cpp   # 로봇 데이터 전용 클라이언트
├── Makefile               # 빌드 스크립트
└── README.md              # 이 파일
```

## 빌드 방법

### 전체 빌드

```bash
make all
```

### 개별 빌드

```bash
make server         # 서버만 빌드
make client         # 기본 클라이언트만 빌드
make robot-client   # 로봇 데이터 클라이언트만 빌드
```

## 실행 방법

### 1. 서버 실행

**기본 포트(8080)로 실행:**

```bash
make run-server
# 또는
./tcp_server
```

**사용자 지정 포트로 실행:**

```bash
make run-server-port
# 또는
./tcp_server <포트번호>
# 예: ./tcp_server 9000
```

### 2. 클라이언트 실행

**기본 텍스트 클라이언트 (localhost:8080):**

```bash
make run-client
# 또는
./tcp_client
```

**로봇 데이터 클라이언트 (localhost:8080):**

```bash
make run-robot-client
# 또는
./robot_data_client
```

**사용자 지정 서버로 연결:**

```bash
make run-client-custom          # 기본 클라이언트
make run-robot-client-custom    # 로봇 데이터 클라이언트
# 또는
./tcp_client <IP주소> <포트번호>
./robot_data_client <IP주소> <포트번호>
```

### 3. 테스트

**기본 텍스트 테스트:**

```bash
make test
```

**로봇 데이터 테스트:**

```bash
make test-robot
```

## 사용 예시

### 텍스트 메시지 통신

**터미널 1 (서버):**

```bash
$ make run-server
TCP 서버가 포트 8080에서 시작되었습니다.
서버를 종료하려면 'q'를 입력하세요.
[SERVER 11:30:15] 새로운 클라이언트 핸들링 시작
받은 텍스트 메시지: Hello, Server!
```

**터미널 2 (클라이언트):**

```bash
$ make run-client
서버에 연결되었습니다: 127.0.0.1:8080
메시지를 입력하세요 (종료하려면 'quit' 입력):
Hello, Server!
서버 응답: Echo: Hello, Server!
quit
```

### 로봇 데이터 통신

**터미널 1 (서버):**

```bash
$ make run-server
TCP 서버가 포트 8080에서 시작되었습니다.
[SERVER 11:31:43] 새로운 클라이언트 핸들링 시작
[SERVER 11:31:43] 바이너리 데이터 수신 (193 bytes)
[SERVER 11:31:43] 파싱된 로봇 데이터: AliveCount=1, Pos=[4952.77,938.72,0.00], Orient=[0.00,0.00,1.81], MaxCRI=0.18
[SERVER 11:31:43] 로봇 데이터 Echo 전송 완료
```

**터미널 2 (로봇 클라이언트):**

```bash
$ make run-robot-client
로봇 데이터 서버에 연결되었습니다: 127.0.0.1:8080
명령어:
  'robot' - 로봇 데이터 전송
  'auto'  - 자동으로 5초마다 로봇 데이터 전송
  'quit'  - 종료

> robot
로봇 데이터 전송 중... (193 bytes)
로봇 데이터 전송 완료: 193 bytes
서버 응답: 로봇 데이터 파싱 성공: AliveCount=1, CRI=0.181199
```

## 코드 구조

### TCP 서버 (`tcp_server.cpp`)

- **TCPServer 클래스**: 메인 서버 로직
- **멀티스레드 처리**: 각 클라이언트를 별도 스레드에서 처리
- **로봇 데이터 파싱**: 193바이트 바이너리 데이터를 구조화된 로봇 데이터로 변환
- **텍스트/바이너리 구분**: 데이터 타입을 자동으로 판별하여 적절히 처리
- **실시간 로깅**: 타임스탬프가 포함된 상세한 서버 로그
- **안전한 종료**: 'q' 입력으로 모든 연결을 정리하고 종료

### 기본 TCP 클라이언트 (`tcp_client.cpp`)

- **TCPClient 클래스**: 클라이언트 연결 및 통신 관리
- **대화형 인터페이스**: 사용자 입력을 받아 서버로 전송
- **텍스트 메시지**: 일반 텍스트 메시지 송수신

### 로봇 데이터 클라이언트 (`robot_data_client.cpp`)

- **RobotDataClient 클래스**: 로봇 데이터 전용 클라이언트
- **바이너리 데이터 생성**: 실제 로봇과 동일한 193바이트 패킷 생성
- **자동 모드**: 5초마다 자동으로 로봇 데이터 전송
- **시뮬레이션**: 랜덤한 로봇 상태 데이터 생성

## 기술적 세부사항

- **소켓 프로그래밍**: BSD 소켓 API 사용
- **멀티스레딩**: std::thread를 사용한 동시 클라이언트 처리
- **바이너리 데이터 처리**: Little Endian 형식의 로봇 데이터 패킷 파싱
- **메모리 관리**: RAII 패턴으로 안전한 리소스 관리
- **오류 처리**: 예외 처리와 반환값 검사
- **실시간 로깅**: 타임스탬프 기반 로그 시스템

## 로봇 데이터 상세

### 패킷 구조 (총 193 bytes)

1. **AliveCount** (1 byte): 생존 카운터
2. **Global Position** (24 bytes): 글로벌 좌표계에서의 위치 (x,y,z mm)
3. **Global Orientation** (24 bytes): 글로벌 좌표계에서의 방위 (rx,ry,rz rad)
4. **Base Velocity** (24 bytes): 베이스 좌표 기준 속도 (vx,vy,vz mm/s)
5. **Base Angular Velocity** (24 bytes): 베이스 좌표 기준 각속도 (rvx,rvy,rvz rad/s)
6. **Joint Rotations** (48 bytes): 6개 관절의 위치 (j1~j6 rad)
7. **Joint Velocities** (48 bytes): 6개 관절의 속도 (j1v~j6v rad/s)

### 데이터 타입 자동 감지

서버는 수신된 데이터를 분석하여 자동으로 텍스트 또는 바이너리 데이터인지 판별합니다:

- **텍스트 데이터**: 일반적인 Echo 응답
- **바이너리 데이터 (193 bytes)**: 로봇 데이터로 파싱하여 상세 로그 출력

## 요구사항

- C++11 이상
- Unix/Linux/macOS 환경
- pthread 라이브러리

## 정리

```bash
make clean    # 컴파일된 파일 삭제
```

## 도움말

```bash
make help     # 사용 가능한 명령어 목록 확인
```

## 확장 가능성

이 TCP 서버/클라이언트는 다음과 같이 확장할 수 있습니다:

- **실시간 로봇 제어**: 제어 명령 패킷 추가
- **데이터베이스 연동**: 로봇 데이터 저장 및 분석
- **웹 인터페이스**: HTTP/WebSocket 기반 모니터링
- **암호화 통신**: TLS/SSL 보안 통신
- **프로토콜 확장**: 추가 센서 데이터 및 제어 명령
- **로깅 시스템**: 파일 기반 로그 저장
- **설정 파일**: JSON/XML 기반 설정 관리

## 실제 사용 시나리오

1. **로봇 시뮬레이터**: 실제 로봇 대신 데이터 생성
2. **데이터 로거**: 로봇으로부터 실시간 데이터 수집
3. **모니터링 시스템**: 로봇 상태 실시간 모니터링
4. **테스트 환경**: 로봇 소프트웨어 개발 및 테스트

## 라이선스

이 프로젝트는 교육 및 개발 목적으로 만들어졌으며 자유롭게 사용하실 수 있습니다.
