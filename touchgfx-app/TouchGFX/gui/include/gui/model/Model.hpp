#ifndef MODEL_HPP
#define MODEL_HPP

#include <stdint.h>

class ModelListener;

/* Holds the board state the UI shows: live PC data (from pc_link, filled by the
 * USART1 interrupt) and the three user LEDs. */
class Model
{
public:
    Model();

    void bind(ModelListener* listener)
    {
        modelListener = listener;
    }

    void tick();

    void toggleLed(uint8_t index);
    bool isLedOn(uint8_t index) const { return (leds >> index) & 1u; }
    uint8_t ledMask() const { return leds; }

protected:
    ModelListener* modelListener;
    uint8_t leds;
    uint32_t lastLines;
    bool linkAlive;
};

#endif // MODEL_HPP
