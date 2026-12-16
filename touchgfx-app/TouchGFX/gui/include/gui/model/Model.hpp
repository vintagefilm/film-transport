#ifndef MODEL_HPP
#define MODEL_HPP

#include <stdint.h>

class ModelListener;

/* Holds the board state the UI shows:
 *  - live PC data (from pc_link, filled by the USART1 interrupt)
 *  - the three user LEDs
 *  - the controls from the I2C NeoKey and the two rotary encoders (from input_link,
 *    filled by the input task): HUE (dial A), ZOOM (dial B) and the colour MODE (key 4) */
class Model
{
public:
    static const uint8_t MODE_COUNT = 4;

    Model();

    void bind(ModelListener* listener)
    {
        modelListener = listener;
    }

    void tick();

    void toggleLed(uint8_t index);
    void nextMode();
    bool isLedOn(uint8_t index) const { return (leds >> index) & 1u; }
    uint8_t ledMask() const { return leds; }
    uint16_t hue() const { return hueDeg; }
    uint8_t zoom() const { return zoomPct; }
    uint8_t mode() const { return modeIndex; }
    bool rainbow() const { return rainbowOn; }
    uint8_t inputsPresent() const { return present; }

    /* 0..359 degrees to 0xRRGGBB at full saturation and brightness */
    static uint32_t hueToRgb(uint16_t hue);

protected:
    void controlsChanged();
    void pushNeoPixels();

    ModelListener* modelListener;
    uint8_t leds;
    uint32_t lastLines;
    bool linkAlive;

    uint16_t hueDeg;
    uint8_t zoomPct;
    uint8_t modeIndex;
    bool rainbowOn;
    uint8_t present;
    int32_t lastDialPos[2];
    bool started;
    uint8_t heldKeys;
};

#endif // MODEL_HPP
