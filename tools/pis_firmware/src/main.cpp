/*
  OpenLaser PIS streamer - ADXL345 at 3200 Hz over USB CDC

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Hardware: FYSETC Portable Input Shaper (RP2040 + ADXL345). Pins from
  FYSETC's official PIS.cfg (github.com/FYSETC/FYSETC-PortableInputShaper):
    CS = GPIO13, SCLK = GPIO10, MOSI = GPIO11, MISO = GPIO12  (= SPI1)

  Protocol (USB CDC, baud rate irrelevant):
    PC -> PIS, single ASCII characters:
      'i'  print an info line:  OLPIS 1 devid=0xE5 rate=3200 range=16g
      's'  start streaming (clears the sensor FIFO first)
      'x'  stop streaming
    PIS -> PC while streaming, binary frames:
      0xA5 0x5A | seq u16 | count u8 | flags u8 | t_us u32 | count x (x,y,z int16)
      little-endian; t_us = micros() when the FIFO was read; flags bit0 =
      FIFO was full (samples may have been lost).
    Text lines (info, errors) never start with 0xA5.

  Scale: full resolution, 3.9 mg/LSB (ADXL345 datasheet), i.e. 256 LSB/g.
*/

#include <Arduino.h>
#include <SPI.h>

static const uint8_t PIN_CS = 13, PIN_SCK = 10, PIN_MOSI = 11, PIN_MISO = 12;

// ADXL345 registers
static const uint8_t REG_DEVID = 0x00, REG_BW_RATE = 0x2C, REG_POWER_CTL = 0x2D,
                     REG_DATA_FORMAT = 0x31, REG_DATAX0 = 0x32, REG_FIFO_CTL = 0x38,
                     REG_FIFO_STATUS = 0x39;

static SPISettings spi_cfg(5000000, MSBFIRST, SPI_MODE3);   // ADXL345: max 5 MHz, mode 3

static void reg_write(uint8_t reg, uint8_t val)
{
    SPI1.beginTransaction(spi_cfg);
    digitalWrite(PIN_CS, LOW);
    SPI1.transfer(reg & 0x3F);
    SPI1.transfer(val);
    digitalWrite(PIN_CS, HIGH);
    SPI1.endTransaction();
}

static uint8_t reg_read(uint8_t reg)
{
    SPI1.beginTransaction(spi_cfg);
    digitalWrite(PIN_CS, LOW);
    SPI1.transfer(0x80 | (reg & 0x3F));
    uint8_t v = SPI1.transfer(0);
    digitalWrite(PIN_CS, HIGH);
    SPI1.endTransaction();
    return v;
}

static void read_xyz(uint8_t *out6)
{
    SPI1.beginTransaction(spi_cfg);
    digitalWrite(PIN_CS, LOW);
    SPI1.transfer(0xC0 | REG_DATAX0);          // read + multi-byte
    for(int i = 0; i < 6; i++)
        out6[i] = SPI1.transfer(0);
    digitalWrite(PIN_CS, HIGH);
    SPI1.endTransaction();
    delayMicroseconds(5);                      // datasheet: >= 5 us between FIFO reads
}

static uint8_t devid;
static bool streaming;
static uint16_t seq;

static void adxl_setup(void)
{
    reg_write(REG_POWER_CTL, 0x00);            // standby while configuring
    reg_write(REG_DATA_FORMAT, 0x0B);          // full resolution, +-16 g, 4-wire SPI
    reg_write(REG_BW_RATE, 0x0F);              // 3200 Hz output data rate
    reg_write(REG_FIFO_CTL, 0x80);             // FIFO stream mode
    reg_write(REG_POWER_CTL, 0x08);            // measure
}

static void fifo_flush(void)
{
    uint8_t d[6];
    for(int i = 0; i < 40; i++) {
        if((reg_read(REG_FIFO_STATUS) & 0x3F) == 0)
            break;
        read_xyz(d);
    }
}

static void info(void)
{
    Serial.printf("OLPIS 1 devid=0x%02X rate=3200 range=16g%s\r\n", devid,
                  devid == 0xE5 ? "" : " ERROR:not-an-ADXL345");
}

void setup()
{
    pinMode(PIN_CS, OUTPUT);
    digitalWrite(PIN_CS, HIGH);
    SPI1.setRX(PIN_MISO);
    SPI1.setTX(PIN_MOSI);
    SPI1.setSCK(PIN_SCK);
    SPI1.begin();
    Serial.begin(115200);
    delay(10);
    devid = reg_read(REG_DEVID);
    adxl_setup();
}

void loop()
{
    while(Serial.available()) {
        int c = Serial.read();
        if(c == 'i') info();
        else if(c == 's') { fifo_flush(); seq = 0; streaming = true; }
        else if(c == 'x') streaming = false;
    }
    if(!streaming)
        return;

    uint8_t st = reg_read(REG_FIFO_STATUS);
    uint8_t n = st & 0x3F;
    if(n < 8)                                   // batch ~8 samples (2.5 ms) per frame
        return;

    static uint8_t frame[10 + 33 * 6];
    uint32_t t = micros();
    frame[0] = 0xA5; frame[1] = 0x5A;
    frame[2] = seq & 0xFF; frame[3] = seq >> 8;
    frame[4] = n;
    frame[5] = (n >= 32) ? 1 : 0;               // FIFO full -> possible loss
    frame[6] = t & 0xFF; frame[7] = (t >> 8) & 0xFF; frame[8] = (t >> 16) & 0xFF; frame[9] = t >> 24;
    for(uint8_t i = 0; i < n; i++)
        read_xyz(&frame[10 + i * 6]);
    Serial.write(frame, 10 + n * 6);
    seq++;
}
