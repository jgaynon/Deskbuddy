// Display chip. Most boards have an ST7789. For an ILI9341, build with
// -DGHOSTLIGHT_ILI9341, or uncomment the next line.
//#define GHOSTLIGHT_ILI9341
#ifdef GHOSTLIGHT_ILI9341
  #define ILI9341_DRIVER
#else
  #define ST7789_DRIVER
#endif
#define TFT_WIDTH 240
#define TFT_HEIGHT 320


//Had to change RGB Order
#define TFT_RGB_ORDER TFT_BGR

//

#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC   2
#define TFT_RST  -1

#define TFT_BL   21
#define TFT_BACKLIGHT_ON HIGH

// ---- Font loading ----
#define LOAD_GLCD   // Font 1. Dette er den viktigste
#define LOAD_FONT2  // Små tall/tekst
#define LOAD_FONT4  // Medium
#define LOAD_FONT6  // Stor
#define LOAD_FONT7  // 7-segment
#define LOAD_FONT8  // Ekstra stor
#define LOAD_GFXFF  // FreeFonts
#define SMOOTH_FONT // anti-aliased fonts from flash (src/ui_fonts.cpp)

#define SPI_FREQUENCY  40000000
// SPI clock frequency for touch controller
#define SPI_TOUCH_FREQUENCY  2500000

// ESP32 Arduino core 4.x no longer defines VSPI_HOST, which TFT_eSPI 2.5.x still
// uses. Map it to the same SPI peripheral so the library compiles.
#if defined(__has_include)
  #if __has_include(<esp_arduino_version.h>)
    #include <esp_arduino_version.h>
  #endif
#endif
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 4) && !defined(VSPI_HOST)
  #define VSPI_HOST SPI3_HOST
#endif