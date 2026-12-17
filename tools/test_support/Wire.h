#pragma once
#include <array>
#include <vector>
#include <cstdint>
#include <cstddef>
struct MockWire {
    uint8_t address = 0;
    bool sht_present = true, ina_present = true;
    std::array<uint16_t, 6> regs{};
    std::array<uint8_t, 6> climate = {0xbe,0xef,0x92,0xbe,0xef,0x92};
    std::vector<uint8_t> tx, rx;
    void begin(int,int) {}
    void setTimeOut(int) {}
    void beginTransmission(uint8_t a) { address=a; tx.clear(); }
    void write(uint8_t b) { tx.push_back(b); }
    void write(const uint8_t *p, size_t count) { tx.insert(tx.end(),p,p+count); }
    int endTransmission(bool = true) {
        if (address == 0x44) return sht_present && tx == std::vector<uint8_t>{0x24,0} ? 0 : 2;
        if (address != 0x40 || !ina_present || tx.empty() || tx.front() >= regs.size()) return 2;
        if (tx.size()==3) regs.at(tx[0])=(tx[1]<<8)|tx[2];
        return 0;
    }
    unsigned requestFrom(uint8_t a,uint8_t count) {
        if (a==0x44 && count==6) rx.assign(climate.begin(),climate.end());
        else if (a==0x40 && count==2) {
            uint16_t v=regs.at(tx.at(0)); rx={uint8_t(v>>8),uint8_t(v)};
        } else return 0;
        return rx.size();
    }
    uint8_t read() { uint8_t b=rx.at(0); rx.erase(rx.begin()); return b; }
};
extern MockWire Wire;
