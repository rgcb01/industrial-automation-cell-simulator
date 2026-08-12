#include "plc/ModbusClient.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace cell {
namespace {

#ifdef _WIN32
using SocketType = SOCKET;
constexpr SocketType InvalidSocket = INVALID_SOCKET;
void closeSocket(SocketType s) { closesocket(s); }
#else
using SocketType = int;
constexpr SocketType InvalidSocket = -1;
void closeSocket(SocketType s) { close(s); }
#endif

uint16_t be16(const std::vector<uint8_t>& data, size_t pos) {
    return static_cast<uint16_t>((data.at(pos) << 8) | data.at(pos + 1));
}

void push16(std::vector<uint8_t>& data, uint16_t value) {
    data.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
    data.push_back(static_cast<uint8_t>(value & 0xff));
}

}  // namespace

ModbusClient::ModbusClient(std::string host, int port, uint8_t unit_id)
    : host_(std::move(host)), port_(port), unit_id_(unit_id) {
#ifdef _WIN32
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#endif
}

ModbusClient::~ModbusClient() {
    close();
#ifdef _WIN32
    WSACleanup();
#endif
}

bool ModbusClient::connect() {
    close();
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* result = nullptr;
    std::string port_text = std::to_string(port_);
    if (getaddrinfo(host_.c_str(), port_text.c_str(), &hints, &result) != 0) {
        setError("getaddrinfo failed for " + host_ + ":" + port_text);
        return false;
    }
    SocketType s = ::socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (s == InvalidSocket) {
        freeaddrinfo(result);
        setError("socket creation failed");
        return false;
    }
    if (::connect(s, result->ai_addr, static_cast<int>(result->ai_addrlen)) != 0) {
        closeSocket(s);
        freeaddrinfo(result);
        setError("connect failed to " + host_ + ":" + port_text);
        return false;
    }
    freeaddrinfo(result);
    socket_ = static_cast<intptr_t>(s);
    return true;
}

void ModbusClient::close() {
    if (socket_ != -1) {
        closeSocket(static_cast<SocketType>(socket_));
        socket_ = -1;
    }
}

bool ModbusClient::connected() const { return socket_ != -1; }
const std::string& ModbusClient::lastError() const { return last_error_; }
const ModbusTiming& ModbusClient::timing() const { return timing_; }

bool ModbusClient::ensureConnected() {
    if (connected()) return true;
    timing_.reconnects += 1;
    return connect();
}

bool ModbusClient::transact(uint8_t function, const std::vector<uint8_t>& payload, std::vector<uint8_t>& response) {
    if (!ensureConnected()) {
        timing_.failures += 1;
        return false;
    }
    std::vector<uint8_t> request;
    push16(request, transaction_id_++);
    push16(request, 0);
    push16(request, static_cast<uint16_t>(payload.size() + 2));
    request.push_back(unit_id_);
    request.push_back(function);
    request.insert(request.end(), payload.begin(), payload.end());

    auto start = std::chrono::steady_clock::now();
    int sent = send(static_cast<SocketType>(socket_), reinterpret_cast<const char*>(request.data()),
                    static_cast<int>(request.size()), 0);
    if (sent != static_cast<int>(request.size())) {
        setError("Modbus send failed");
        close();
        timing_.failures += 1;
        return false;
    }

    uint8_t header[7]{};
    int received = recv(static_cast<SocketType>(socket_), reinterpret_cast<char*>(header), 7, MSG_WAITALL);
    if (received != 7) {
        setError("Modbus header receive failed");
        close();
        timing_.failures += 1;
        return false;
    }
    uint16_t length = static_cast<uint16_t>((header[4] << 8) | header[5]);
    std::vector<uint8_t> pdu(length - 1);
    received = recv(static_cast<SocketType>(socket_), reinterpret_cast<char*>(pdu.data()), static_cast<int>(pdu.size()), MSG_WAITALL);
    if (received != static_cast<int>(pdu.size())) {
        setError("Modbus payload receive failed");
        close();
        timing_.failures += 1;
        return false;
    }
    auto end = std::chrono::steady_clock::now();
    timing_.poll_count += 1;
    timing_.round_trip_ms.push_back(std::chrono::duration<double, std::milli>(end - start).count());

    if (!pdu.empty() && (pdu[0] & 0x80)) {
        setError("Modbus exception response for function " + std::to_string(function));
        timing_.failures += 1;
        return false;
    }
    response = std::move(pdu);
    return true;
}

bool ModbusClient::readCoils(uint16_t offset, uint16_t count, std::vector<bool>& values) {
    std::vector<uint8_t> payload, response;
    push16(payload, offset);
    push16(payload, count);
    if (!transact(1, payload, response) || response.size() < 2) return false;
    values.assign(count, false);
    for (uint16_t i = 0; i < count; ++i) values[i] = (response[2 + i / 8] >> (i % 8)) & 1;
    return true;
}

bool ModbusClient::readDiscreteInputs(uint16_t offset, uint16_t count, std::vector<bool>& values) {
    std::vector<uint8_t> payload, response;
    push16(payload, offset);
    push16(payload, count);
    if (!transact(2, payload, response) || response.size() < 2) return false;
    values.assign(count, false);
    for (uint16_t i = 0; i < count; ++i) values[i] = (response[2 + i / 8] >> (i % 8)) & 1;
    return true;
}

bool ModbusClient::readHoldingRegisters(uint16_t offset, uint16_t count, std::vector<uint16_t>& values) {
    std::vector<uint8_t> payload, response;
    push16(payload, offset);
    push16(payload, count);
    if (!transact(3, payload, response) || response.size() < 2) return false;
    values.assign(count, 0);
    for (uint16_t i = 0; i < count; ++i) values[i] = be16(response, 2 + i * 2);
    return true;
}

bool ModbusClient::writeSingleCoil(uint16_t offset, bool value) {
    std::vector<uint8_t> payload, response;
    push16(payload, offset);
    push16(payload, value ? 0xff00 : 0x0000);
    return transact(5, payload, response);
}

bool ModbusClient::writeMultipleCoils(uint16_t offset, const std::vector<bool>& values) {
    std::vector<uint8_t> payload, response;
    push16(payload, offset);
    push16(payload, static_cast<uint16_t>(values.size()));
    payload.push_back(static_cast<uint8_t>((values.size() + 7) / 8));
    for (size_t byte = 0; byte < (values.size() + 7) / 8; ++byte) {
        uint8_t packed = 0;
        for (int bit = 0; bit < 8; ++bit) {
            size_t i = byte * 8 + bit;
            if (i < values.size() && values[i]) packed |= static_cast<uint8_t>(1u << bit);
        }
        payload.push_back(packed);
    }
    return transact(15, payload, response);
}

void ModbusClient::setError(const std::string& message) { last_error_ = message; }

}  // namespace cell
