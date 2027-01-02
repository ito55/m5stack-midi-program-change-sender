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
// GM Level 1 instrument names
// -----------------------------------------------------------------------------

// GM program numbers are 1-based.
// MIDI Program Change data bytes are 0-based.

static const char * const gmInstrumentNames[] = {
    "Acoustic Grand Piano",       // 1
    "Bright Acoustic Piano",      // 2
    "Electric Grand Piano",       // 3
    "Honky-tonk Piano",           // 4
    "Electric Piano 1",           // 5
    "Electric Piano 2",           // 6
    "Harpsichord",                // 7
    "Clavi",                      // 8

    "Celesta",                    // 9
    "Glockenspiel",               // 10
    "Music Box",                  // 11
    "Vibraphone",                 // 12
    "Marimba",                    // 13
    "Xylophone",                  // 14
    "Tubular Bells",              // 15
    "Dulcimer",                   // 16

    "Drawbar Organ",              // 17
    "Percussive Organ",           // 18
    "Rock Organ",                 // 19
    "Church Organ",               // 20
    "Reed Organ",                 // 21
    "Accordion",                  // 22
    "Harmonica",                  // 23
    "Tango Accordion",            // 24

    "Acoustic Guitar (nylon)",    // 25
    "Acoustic Guitar (steel)",    // 26
    "Electric Guitar (jazz)",     // 27
    "Electric Guitar (clean)",    // 28
    "Electric Guitar (muted)",    // 29
    "Overdriven Guitar",          // 30
    "Distortion Guitar",          // 31
    "Guitar harmonics",           // 32

    "Acoustic Bass",              // 33
    "Electric Bass (finger)",     // 34
    "Electric Bass (pick)",       // 35
    "Fretless Bass",              // 36
    "Slap Bass 1",                // 37
    "Slap Bass 2",                // 38
    "Synth Bass 1",               // 39
    "Synth Bass 2",               // 40

    "Violin",                     // 41
    "Viola",                      // 42
    "Cello",                      // 43
    "Contrabass",                 // 44
    "Tremolo Strings",             // 45
    "Pizzicato Strings",          // 46
    "Orchestral Harp",            // 47
    "Timpani",                    // 48

    "String Ensemble 1",          // 49
    "String Ensemble 2",          // 50
    "Synth Strings 1",            // 51
    "Synth Strings 2",            // 52
    "Choir Aahs",                 // 53
    "Voice Oohs",                 // 54
    "Synth Voice",                // 55
    "Orchestra Hit",              // 56

    "Trumpet",                    // 57
    "Trombone",                   // 58
    "Tuba",                       // 59
    "Muted Trumpet",              // 60
    "French Horn",                // 61
    "Brass Section",              // 62
    "Synth Brass 1",              // 63
    "Synth Brass 2",              // 64

    "Soprano Sax",                // 65
    "Alto Sax",                   // 66
    "Tenor Sax",                  // 67
    "Baritone Sax",               // 68
    "Oboe",                       // 69
    "English Horn",               // 70
    "Bassoon",                    // 71
    "Clarinet",                   // 72

    "Piccolo",                    // 73
    "Flute",                      // 74
    "Recorder",                   // 75
    "Pan Flute",                  // 76
    "Blown Bottle",               // 77
    "Shakuhachi",                 // 78
    "Whistle",                    // 79
    "Ocarina",                    // 80

    "Lead 1 (square)",            // 81
    "Lead 2 (sawtooth)",          // 82
    "Lead 3 (calliope)",          // 83
    "Lead 4 (chiff)",             // 84
    "Lead 5 (charang)",           // 85
    "Lead 6 (voice)",             // 86
    "Lead 7 (fifths)",            // 87
    "Lead 8 (bass + lead)",       // 88

    "Pad 1 (new age)",            // 89
    "Pad 2 (warm)",               // 90
    "Pad 3 (polysynth)",          // 91
    "Pad 4 (choir)",              // 92
    "Pad 5 (bowed)",               // 93
    "Pad 6 (metallic)",           // 94
    "Pad 7 (halo)",               // 95
    "Pad 8 (sweep)",               // 96

    "FX 1 (rain)",                // 97
    "FX 2 (soundtrack)",          // 98
    "FX 3 (crystal)",             // 99
    "FX 4 (atmosphere)",          // 100
    "FX 5 (brightness)",          // 101
    "FX 6 (goblins)",             // 102
    "FX 7 (echoes)",              // 103
    "FX 8 (sci-fi)",              // 104

    "Sitar",                      // 105
    "Banjo",                      // 106
    "Shamisen",                   // 107
    "Koto",                       // 108
    "Kalimba",                    // 109
    "Bag pipe",                   // 110
    "Fiddle",                     // 111
    "Shanai",                     // 112

    "Tinkle Bell",                // 113
    "Agogo",                      // 114
    "Steel Drums",                // 115
    "Woodblock",                  // 116
    "Taiko Drum",                 // 117
    "Melodic Tom",                // 118
    "Synth Drum",                 // 119
    "Reverse Cymbal",             // 120

    "Guitar Fret Noise",          // 121
    "Breath Noise",               // 122
    "Seashore",                   // 123
    "Bird Tweet",                 // 124
    "Telephone Ring",             // 125
    "Helicopter",                 // 126
    "Applause",                   // 127
    "Gunshot"                     // 128
};

static constexpr size_t GM_INSTRUMENT_COUNT =
    sizeof(gmInstrumentNames) / sizeof(gmInstrumentNames[0]);

const char *getGMInstrumentName(int programNumber)
{
    if (programNumber < MIN_PROGRAM_NUMBER ||
        programNumber > MAX_PROGRAM_NUMBER) {
        return "";
    }

    return gmInstrumentNames[programNumber - 1];
}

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
void printInstrumentNameCanvas(M5Canvas &canvas, int programNumber);
void printInstrumentNameDisplay(int programNumber);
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

void printInstrumentNameCanvas(M5Canvas &canvas, int programNumber)
{
    canvas.print(getGMInstrumentName(programNumber));
}

void printInstrumentNameDisplay(int programNumber)
{
    M5.Display.print(getGMInstrumentName(programNumber));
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

    // Display the GM instrument name below the selected program number.
    screenCanvas.setTextSize(2);
    screenCanvas.setTextColor(TFT_CYAN);
    screenCanvas.setCursor(20, 140);
    printInstrumentNameCanvas(screenCanvas, selectedProgram);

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

    // Display the GM instrument name below the selected program number.
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(TFT_CYAN);
    M5.Display.setCursor(20, 140);
    printInstrumentNameDisplay(selectedProgram);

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
        encoder.begin(&Wire, ENCODER_ADDR, ex_sda, ex_scl);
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