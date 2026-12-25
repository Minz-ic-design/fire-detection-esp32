#include <cassert>
#include <cmath>
#include <cstdio>
#include "Wire.h"
#include "sensors.h"
MockWire Wire;
int main() {
    initSensors();
    Wire.regs[2]=(1250<<3)|2;
    Wire.regs[4]=uint16_t(-1250);
    readEnvironment(); // first pass initializes the INA219
    auto r=readEnvironment();
    assert(r.climate_ok && r.meter_ok && Wire.regs[5]==4096);
    assert(std::fabs(r.temp-(-45+175*48879/65535.0))<0.01);
    assert(std::fabs(r.rh-100*48879/65535.0)<0.01);
    assert(r.gas==2400 && r.bus_mv==5000 && r.current_ma==-125);
    Wire.climate[2]^=1;
    assert(!readEnvironment().climate_ok);
    Wire.climate[2]^=1;
    Wire.climate[5]^=1;
    assert(!readEnvironment().climate_ok);
    Wire.climate[5]^=1;
    const auto valid_climate = Wire.climate;
    Wire.climate = {0xff, 0xff, 0xac, 0xbe, 0xef, 0x92};
    assert(!readEnvironment().climate_ok); // CRC-valid 130 C exceeds the specified range.
    Wire.climate = valid_climate;
    assert(readEnvironment().climate_ok);
    Wire.sht_present=false;
    assert(!readEnvironment().climate_ok);
    Wire.regs[2]|=1;
    assert(!readEnvironment().meter_ok);
    Wire.regs[2]=0;
    assert(!readEnvironment().meter_ok);
    Wire.ina_present=false;
    assert(!readEnvironment().meter_ok);
    Wire.ina_present=true;
    Wire.regs[2]=2;
    assert(readEnvironment().meter_ok);
    puts("Driver tests passed: decoding, CRC, NACK, overflow, readiness, recovery");
}
