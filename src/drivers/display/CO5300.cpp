#include "boards/Board.h"
#ifdef FW_HAS_CO5300
#include <driver/spi_master.h>
#include <Fireworks.h>

namespace {
constexpr int blockPixels = 4096;
DMA_ATTR uint16_t buffers[2][blockPixels];
spi_device_handle_t device;
spi_transaction_t transfer;
bool pending;
unsigned nextBuffer;

bool beginBus() {
  spi_bus_config_t cfg{};
  cfg.sclk_io_num = board::lcdClk;
  cfg.mosi_io_num = board::lcdD0;
  cfg.miso_io_num = board::lcdD1;
  cfg.quadwp_io_num = board::lcdD2;
  cfg.quadhd_io_num = board::lcdD3;
  cfg.data4_io_num = cfg.data5_io_num = cfg.data6_io_num = cfg.data7_io_num = -1;
  cfg.max_transfer_sz = sizeof(buffers[0]);
  if (spi_bus_initialize(SPI2_HOST, &cfg, SPI_DMA_CH_AUTO) != ESP_OK) return false;
  spi_device_interface_config_t lcd{};
  lcd.command_bits = 8;
  lcd.address_bits = 24;
  lcd.clock_speed_hz = 80000000;
  lcd.spics_io_num = board::lcdCs;
  lcd.flags = SPI_DEVICE_HALFDUPLEX;
  lcd.queue_size = 1;
  if (spi_bus_add_device(SPI2_HOST, &lcd, &device) != ESP_OK) return false;
  return spi_device_acquire_bus(device, portMAX_DELAY) == ESP_OK;
}

void finishTransfer() {
  if (!pending) return;
  ESP_ERROR_CHECK(spi_device_polling_end(device, portMAX_DELAY));
  pending = false;
}

// CO5300 register writes use one data lane. Pixel data uses all four.
void command(uint8_t reg, int value = -1, int last = -1) {
  finishTransfer();
  spi_transaction_t tx{};
  tx.cmd = 0x02;
  tx.addr = uint32_t(reg) << 8;
  if (value >= 0) {
    tx.flags = SPI_TRANS_USE_TXDATA;
    tx.length = last < 0 ? 8 : 32;
    tx.tx_data[0] = last < 0 ? value : value >> 8;
    tx.tx_data[1] = value;
    tx.tx_data[2] = last >> 8;
    tx.tx_data[3] = last;
  }
  ESP_ERROR_CHECK(spi_device_polling_transmit(device, &tx));
}

void sendBlock(int x, int y, int w, int h, const uint16_t *block) {
  command(0x2A, x, x+w-1);
  command(0x2B, y, y+h-1);
  command(0x2C);
  transfer.flags = SPI_TRANS_MODE_QIO;
  transfer.cmd = 0x32;
  transfer.addr = 0x003C00;
  transfer.tx_buffer = block;
  transfer.length = w*h*16;
  ESP_ERROR_CHECK(spi_device_polling_start(device, &transfer, portMAX_DELAY));
  pending = true;
}
} // namespace

bool FireworksDisplay::beginPanel(uint8_t initialRotation) {
  if (!beginBus()) return false;
  pinMode(board::lcdReset, OUTPUT);
  digitalWrite(board::lcdReset, HIGH);
  delay(10);
  digitalWrite(board::lcdReset, LOW);
  delay(200);
  digitalWrite(board::lcdReset, HIGH);
  delay(200);
  command(0x11);  // sleep out
  delay(120);
  command(0xFE, 0);
  command(0xC4, 0x80);  // QSPI
  command(0x3A, 0x55);  // RGB565
  command(0x53, 0x20);
  command(0x63, 0xFF);
  command(0x29);
  command(0x51, 208);
  command(0x58, 0);
  delay(10);
  command(0x20);
  command(0x36, 0xA0);  // Waveshare 05_LVGL_Widgets orientation
  setAttribute(PSRAM_ENABLE, true);
  setRotation(initialRotation);
  return true;
}

void FireworksDisplay::setBrightness(uint8_t value) {
  command(0x51, value);
}

void FireworksDisplay::setRotation(uint8_t r) {
  rotation = r & 3;
  _width = _height = 480;
  resetViewport();
}

void FireworksDisplay::pushRegion(int x, int y, int w, int h,
                                  uint16_t *pixels, int stride) {
  // Batch cropped rows in internal RAM. Sprite bytes are already big-endian.
  // Use even 2x2 boundaries even for single stars/windows.
  // Only full-stride scene pixels have neighbours available on both sides.
  if (stride == _width) {
    if (x & 1) { --x; --pixels; ++w; }
    w += w & 1;
    if (y & 1) { --y; pixels -= stride; ++h; }
    h += h & 1;
  }
  while (h > 0) {
    int rows = min(h, 4096 / w);
    int left = x, top = y;
    // Fill the other DMA buffer while the previous transfer is on the wire.
    uint16_t *block = buffers[nextBuffer];
    nextBuffer ^= 1;
    if (rows > 1) rows &= ~1;
    // Keep the vendor scan direction. Reverse both the window and its pixels.
    if (rotation == 1) {
      left = _width - x - w;
      top = _height - y - rows;
      uint16_t *end = block + w * rows;
      for (int i = 0; i < rows; ++i)
        for (int j = 0; j < w; ++j) *--end = pixels[i * stride + j];
    } else {
      for (int i = 0; i < rows; ++i)
        memcpy(block + i * w, pixels + i * stride, w * sizeof(uint16_t));
    }
    // Composite after alignment, including partial tiles and single stars.
    // The DMA block is already in panel order, the overlay is in screen order.
    for (const auto *layer : {&fpsOverlay, &batteryOverlay}) {
      const auto &o = *layer;
      if (!o.pixels || x >= o.x + o.w || x + w <= o.x ||
          y >= o.y + o.h || y + rows <= o.y) continue;
      int x0 = max(x, o.x), x1 = min(x + w, o.x + o.w);
      int y1 = min(y + rows, o.y + o.h);
      for (int sy = max(y, o.y); sy < y1; ++sy) {
        const uint16_t *src = o.pixels + (sy - o.y) * o.w + (x0 - o.x);
        int offset = (sy - y) * w + (x0 - x);
        if (rotation == 1) {
          uint16_t *end = block + w * rows - offset;
          for (int sx = x0; sx < x1; ++sx) *--end = *src++;
        } else {
          memcpy(block + offset, src, (x1 - x0) * sizeof(uint16_t));
        }
      }
    }
    sendBlock(left, top, w, rows, block);
    h -= rows;
    y += rows;
    if (h) pixels += rows * stride;
  }
  finishTransfer();
}
#endif
