#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cell {

struct ModbusTiming {
    int poll_count = 0;
    int failures = 0;
    int reconnects = 0;
    std::vector<double> round_trip_ms;
};

class ModbusClient {
public:
    ModbusClient(std::string host, int port, uint8_t unit_id = 1);
    ~ModbusClient();

    bool connect();
    void close();
    bool connected() const;
    const std::string& lastError() const;
    const ModbusTiming& timing() const;

    bool readCoils(uint16_t offset, uint16_t count, std::vector<bool>& values);
    bool readDiscreteInputs(uint16_t offset, uint16_t count, std::vector<bool>& values);
    bool readHoldingRegisters(uint16_t offset, uint16_t count, std::vector<uint16_t>& values);
    bool writeSingleCoil(uint16_t offset, bool value);
    bool writeMultipleCoils(uint16_t offset, const std::vector<bool>& values);

private:
    std::string host_;
    int port_ = 502;
    uint8_t unit_id_ = 1;
    uint16_t transaction_id_ = 1;
    intptr_t socket_ = -1;
    std::string last_error_;
    ModbusTiming timing_;

    bool ensureConnected();
    bool transact(uint8_t function, const std::vector<uint8_t>& payload, std::vector<uint8_t>& response);
    void setError(const std::string& message);
};

}  // namespace cell
