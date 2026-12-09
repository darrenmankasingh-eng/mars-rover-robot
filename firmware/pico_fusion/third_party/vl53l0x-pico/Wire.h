#ifndef VL53L0X_PICO_WIRE_H
#define VL53L0X_PICO_WIRE_H

#include <stdint.h>
#include <stddef.h>
#include "hardware/i2c.h"

class TwoWire
{
public:
    explicit TwoWire(i2c_inst_t *instance);

    void beginTransmission(uint8_t address);
    size_t write(uint8_t value);
    uint8_t endTransmission();
    uint8_t requestFrom(uint8_t address, uint8_t count);
    int read();

    void clearError();
    bool hasError() const;

private:
    static constexpr size_t BUFFER_SIZE = 32;
    static constexpr uint32_t TIMEOUT_US = 3000;

    i2c_inst_t *instance_;
    uint8_t address_ = 0;

    uint8_t tx_buffer_[BUFFER_SIZE] = {};
    uint8_t rx_buffer_[BUFFER_SIZE] = {};

    size_t tx_length_ = 0;
    size_t rx_length_ = 0;
    size_t rx_position_ = 0;

    bool error_ = false;
    bool tx_overflow_ = false;
};

extern TwoWire Wire;

#endif
