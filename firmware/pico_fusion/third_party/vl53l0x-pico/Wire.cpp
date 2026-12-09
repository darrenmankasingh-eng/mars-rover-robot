#include "Wire.h"

TwoWire Wire(i2c1);

TwoWire::TwoWire(i2c_inst_t *instance)
    : instance_(instance)
{
}

void TwoWire::beginTransmission(uint8_t address)
{
    address_ = address;
    tx_length_ = 0;
    tx_overflow_ = false;
    rx_length_ = 0;
    rx_position_ = 0;
}

size_t TwoWire::write(uint8_t value)
{
    if (error_)
    {
        return 0;
    }

    if (tx_length_ >= BUFFER_SIZE)
    {
        error_ = true;
        tx_overflow_ = true;
        return 0;
    }

    tx_buffer_[tx_length_++] = value;
    return 1;
}

uint8_t TwoWire::endTransmission()
{
    if (error_ || tx_overflow_ || tx_length_ == 0)
    {
        error_ = true;
        return 4;
    }

    int result = i2c_write_timeout_us(
        instance_,
        address_,
        tx_buffer_,
        tx_length_,
        false,
        TIMEOUT_US
    );

    if (result != static_cast<int>(tx_length_))
    {
        error_ = true;
        return 4;
    }

    return 0;
}

uint8_t TwoWire::requestFrom(
    uint8_t address,
    uint8_t count)
{
    rx_length_ = 0;
    rx_position_ = 0;

    if (error_ || count == 0 || count > BUFFER_SIZE)
    {
        error_ = true;
        return 0;
    }

    int result = i2c_read_timeout_us(
        instance_,
        address,
        rx_buffer_,
        count,
        false,
        TIMEOUT_US
    );

    if (result != static_cast<int>(count))
    {
        error_ = true;
        return 0;
    }

    rx_length_ = count;
    return count;
}

int TwoWire::read()
{
    if (error_ || rx_position_ >= rx_length_)
    {
        error_ = true;

        // Pico-specific fallback, not Arduino semantics.
        // Callers must reject results when hasError() is true.
        return 0;
    }

    return rx_buffer_[rx_position_++];
}

void TwoWire::clearError()
{
    error_ = false;
    tx_length_ = 0;
    tx_overflow_ = false;
    rx_length_ = 0;
    rx_position_ = 0;
}

bool TwoWire::hasError() const
{
    return error_;
}
