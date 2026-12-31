/*
 * M5Stack MIDI Program Change Sender
 *
 * Hardware:
 * - M5Stack Core2 v1.1
 * - Unit Encoder (U135) connected to Core2 PORT.A
 * - ExtPort for Core2 connected to Core2 PORT.C
 * - Unit MIDI (U187) connected to PORT.C on ExtPort
 *
 * Unit Encoder:
 * - I2C SDA: GPIO32
 * - I2C SCL: GPIO33
 * - I2C bus: controller 1 (separate from Core2 internal I2C)
 *
 * Unit MIDI:
 * - UART RX: GPIO14
 * - UART TX: GPIO13
 * - Baud rate: 31250
 *
 * Set the Unit MIDI switch to SEPARATE mode when using its MIDI OUT
 * connector to send MIDI messages to an external device.
 */

#include <M5Unified.h>
#include <Wire.h>
#include <Unit_Encoder.h>

// -----------------------------------------------------------------------------
// Hardware configuration
// -----------------------------------------------------------------------------

static constexpr int ENCODER_SDA_PIN = 32;
static constexpr int ENCODER_SCL_PIN = 33;

static constexpr int MIDI_RX_PIN = 14;
static constexpr int MIDI_TX_PIN = 13;
static constexpr uint32_t MIDI_BAUD_RATE = 31250;

static constexpr uint8_t MIDI_CHANNEL = 1;  // 1-16

// Set to -1 if clockwise rotation decreases the selected program number.
static constexpr int ENCODER_DIRECTION = 1;

// Unit Encoder reports 2 counts per detent (1 count at the midpoint between clicks).
static constexpr int ENCODER_COUNTS_PER_CLICK = 2;

// -----------------------------------------------------------------------------
// Program configuration
// -----------------------------------------------------------------------------

static constexpr int MIN_PROGRAM_NUMBER = 1;
static constexpr int MAX_PROGRAM_NUMBER = 128;

static constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
static constexpr uint32_t LOOP_DELAY_MS = 5;

// -----------------------------------------------------------------------------
// Devices and state
// -----------------------------------------------------------------------------

// Use the second ESP32 I2C controller for PORT.A.
// Core2's internal I2C devices use the other controller.
Unit_Encoder encoder;

M5Canvas screenCanvas(&M5.Display);
bool canvasReady = false;

int selectedProgram = MIN_PROGRAM_NUMBER;
int lastSentProgram = 0;  // 0 means no Program Change has been sent yet.

int16_t previousEncoderValue = 0;
int encoderStepAccumulator = 0;

bool rawButtonState = false;
bool stableButtonState = false;
uint32_t buttonStateChangedAt = 0;

// -----------------------------------------------------------------------------
// Forward declarations
// -----------------------------------------------------------------------------

void printProgramNumberCanvas(M5Canvas &canvas, int programNumber);
void printProgramNumberDisplay(int programNumber);
void drawScreenCanvas();
void drawScreenDirect();
void drawScreen();
void sendProgramChange(int programNumber);
void updateEncoder();
void updateEncoderButton();

// -----------------------------------------------------------------------------
// Display
// -----------------------------------------------------------------------------

void printProgramNumberCanvas(M5Canvas &canvas, int programNumber)
{
    if (programNumber < 100) {
        canvas.print('0');
    }
    if (programNumber < 10) {
        canvas.print('0');
    }
    canvas.print(programNumber);
}

void printProgramNumberDisplay(int programNumber)
{
    if (programNumber < 100) {
        M5.Display.print('0');
    }
    if (programNumber < 10) {
        M5.Display.print('0');
    }
    M5.Display.print(programNumber);
}

void drawScreenCanvas()
{
    screenCanvas.fillScreen(TFT_BLACK);

    screenCanvas.setTextColor(TFT_WHITE);
    screenCanvas.setTextSize(2);
    screenCanvas.setCursor(16, 18);
    screenCanvas.print("MIDI Program Change");

    screenCanvas.setTextSize(1);
    screenCanvas.setTextColor(TFT_WHITE);
    screenCanvas.setCursor(20, 68);
    screenCanvas.print("SELECTED");

    screenCanvas.setCursor(175, 68);
    screenCanvas.print("LAST SENT");

    screenCanvas.setTextSize(4);
    screenCanvas.setTextColor(TFT_CYAN);
    screenCanvas.setCursor(20, 90);
    printProgramNumberCanvas(screenCanvas, selectedProgram);

    screenCanvas.setTextColor(TFT_GREEN);
    screenCanvas.setCursor(175, 90);
    if (lastSentProgram == 0) {
        screenCanvas.print("---");
    } else {
        printProgramNumberCanvas(screenCanvas, lastSentProgram);
    }

    screenCanvas.setTextSize(1);
    screenCanvas.setTextColor(TFT_WHITE);
    screenCanvas.setCursor(20, 180);
    screenCanvas.print("Rotate: Select   Push: Send");

    screenCanvas.setTextColor(TFT_WHITE);
    screenCanvas.setCursor(20, 205);
    screenCanvas.printf("MIDI Channel: %u", MIDI_CHANNEL);

    screenCanvas.pushSprite(0, 0);
}

void drawScreenDirect()
{
    M5.Display.fillScreen(TFT_BLACK);

    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(16, 18);
    M5.Display.print("MIDI Program Change");

    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setCursor(20, 68);
    M5.Display.print("SELECTED");

    M5.Display.setCursor(175, 68);
    M5.Display.print("LAST SENT");

    M5.Display.setTextSize(4);
    M5.Display.setTextColor(TFT_CYAN);
    M5.Display.setCursor(20, 90);
    printProgramNumberDisplay(selectedProgram);

    M5.Display.setTextColor(TFT_GREEN);
    M5.Display.setCursor(175, 90);
    if (lastSentProgram == 0) {
        M5.Display.print("---");
    } else {
        printProgramNumberDisplay(lastSentProgram);
    }

    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setCursor(20, 180);
    M5.Display.print("Rotate: Select   Push: Send");

    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setCursor(20, 205);
    M5.Display.printf("MIDI Channel: %u", MIDI_CHANNEL);
}

void initCanvas()
{
    screenCanvas.setColorDepth(16);
    canvasReady = screenCanvas.createSprite(
        M5.Display.width(),
        M5.Display.height()
    );

    if (!canvasReady) {
        // Fallback to 8-bit color depth if 16-bit allocation fails.
        screenCanvas.setColorDepth(8);
        canvasReady = screenCanvas.createSprite(
            M5.Display.width(),
            M5.Display.height()
        );
    }

    if (!canvasReady) {
        Serial.println("Warning: M5Canvas allocation failed; using direct draw.");
    }
}

void drawScreen()
{
    if (canvasReady) {
        drawScreenCanvas();
    } else {
        drawScreenDirect();
    }
}

// -----------------------------------------------------------------------------
// MIDI
// -----------------------------------------------------------------------------

void sendProgramChange(int programNumber)
{
    // The user interface uses GM numbering (1-128).
    // MIDI Program Change data bytes use zero-based numbering (0-127).
    const uint8_t statusByte =
        static_cast<uint8_t>(0xC0 | ((MIDI_CHANNEL - 1) & 0x0F));
    const uint8_t programByte =
        static_cast<uint8_t>(programNumber - 1);

    Serial2.write(statusByte);
    Serial2.write(programByte);

    lastSentProgram = programNumber;

    Serial.printf(
        "Program Change: channel=%u, GM program=%d, MIDI data=%u\n",
        MIDI_CHANNEL,
        programNumber,
        programByte
    );

    drawScreen();
}

// -----------------------------------------------------------------------------
// Encoder
// -----------------------------------------------------------------------------

void updateEncoder()
{
    const int16_t currentEncoderValue = encoder.getEncoderValue();

    // The encoder reports a signed 16-bit cumulative count.
    // Casting the difference to int16_t also handles counter rollover.
    const int16_t delta =
        static_cast<int16_t>(currentEncoderValue - previousEncoderValue);

    previousEncoderValue = currentEncoderValue;

    if (delta == 0) {
        return;
    }

    encoderStepAccumulator += static_cast<int>(delta);

    const int clicks = encoderStepAccumulator / ENCODER_COUNTS_PER_CLICK;
    if (clicks == 0) {
        return;
    }

    // Consume only the full clicks and retain any remainder (+/-1).
    encoderStepAccumulator -= clicks * ENCODER_COUNTS_PER_CLICK;

    int newProgram = selectedProgram + (clicks * ENCODER_DIRECTION);

    if (newProgram < MIN_PROGRAM_NUMBER) {
        newProgram = MIN_PROGRAM_NUMBER;
    } else if (newProgram > MAX_PROGRAM_NUMBER) {
        newProgram = MAX_PROGRAM_NUMBER;
    }

    if (newProgram != selectedProgram) {
        selectedProgram = newProgram;
        drawScreen();

        Serial.printf("Selected program: %d\n", selectedProgram);
    }
}

void updateEncoderButton()
{
    const bool currentRawState = encoder.getButtonStatus();

    if (currentRawState != rawButtonState) {
        rawButtonState = currentRawState;
        buttonStateChangedAt = millis();
    }

    if ((millis() - buttonStateChangedAt) >= BUTTON_DEBOUNCE_MS &&
        stableButtonState != rawButtonState) {

        stableButtonState = rawButtonState;

        // The Unit Encoder library reports true while the button is pressed.
        if (stableButtonState) {
            sendProgramChange(selectedProgram);
        }
    }
}

// -----------------------------------------------------------------------------
// Arduino
// -----------------------------------------------------------------------------

void setup()
{
    Serial.begin(115200);

    auto config = M5.config();
    M5.begin(config);

    M5.Display.setRotation(0);
    initCanvas();

    // Initialize Unit Encoder on a separate I2C controller using Core2 PORT.A.
    int ex_sda = M5.getPin(m5::ex_i2c_sda);
    int ex_scl = M5.getPin(m5::ex_i2c_scl);
    if (ex_sda >= 0 && ex_scl >= 0) {
        encoder.begin(&Wire, ENCODER_ADDR, ex_sda, ex_scl); // I2C address for encoder: 0x40 (ENCODER_ADDR defined in Unit_Encoder.h)
    } else {
        encoder.begin(&Wire);
    }

    // Initialize Unit MIDI UART on Core2 PORT.C via ExtPort for Core2.
    Serial2.begin(
        MIDI_BAUD_RATE,
        SERIAL_8N1,
        MIDI_RX_PIN,
        MIDI_TX_PIN
    );

    previousEncoderValue = encoder.getEncoderValue();
    encoderStepAccumulator = 0;

    rawButtonState = encoder.getButtonStatus();
    stableButtonState = rawButtonState;
    buttonStateChangedAt = millis();

    drawScreen();

    Serial.println("M5Stack MIDI Program Change Sender started.");
}

void loop()
{
    M5.update();

    updateEncoder();
    updateEncoderButton();

    delay(LOOP_DELAY_MS);
}