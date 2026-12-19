#ifndef MODEL_HPP
#define MODEL_HPP

#include <stdint.h>

class ModelListener;

/* The transport control panel.
 *
 * Inputs:  the NeoKey keys (keys 1-4 left board, 5-8 right board), the two encoders (dial A framing, dial B
 *          exposure) and the touch buttons on the screen.
 * Output:  machine_link (transport, framing, exposure, steps), which the link
 *          task sends to the machine.
 * Back:    telemetry from the machine (frame count, fps, indicator flags). */
class Model
{
public:
    /* Everything a key or a touch button can do. */
    enum Action
    {
        ACT_NONE = 0,
        ACT_STOP,
        ACT_PLAY_PAUSE,   /* moving -> pause, otherwise play forward */
        ACT_PLAY_FWD,
        ACT_PLAY_REV,
        ACT_FAST_FWD,
        ACT_FAST_REV,
        ACT_STEP_FWD,     /* one frame forward (pauses first if moving) */
        ACT_STEP_REV,
        ACT_FWD,          /* moving -> play forward, otherwise step one frame forward */
        ACT_REV,          /* moving -> play reverse, otherwise step one frame back */
        ACT_TENSION,      /* film tension on / off (screen) */
        ACT_LAMP,         /* preview lamp on / off (screen) */
        ACT_PLAY_REV_PAUSE, /* playing reverse -> pause, otherwise play reverse */
        ACT_FPS,          /* next run speed: 6, 12, 16, 18, 24 fps (screen) */
        ACT_COUNTER_RESET, /* zero the frame counter here (hold the counter on screen) */
        ACT_COUNT
    };

    /* How a transport key or button looks: off (spare key), white at rest,
     * green while its function runs, red after it was stopped. */
    enum Look { LOOK_OFF = 0, LOOK_REST, LOOK_RUN, LOOK_STOPPED };
    static uint8_t lookFor(uint8_t action, uint8_t transport, uint8_t stoppedFrom);
    uint8_t stoppedFrom() const { return lastStopped; }

    /* why the film may not move */
    enum Block { BLOCK_NONE = 0, BLOCK_NO_TENSION, BLOCK_LAMP_ON, BLOCK_NO_LINK };

    static const int16_t FRAMING_LIMIT = 500;
    static const uint16_t EXPOSURE_MAX = 1000;

    Model();

    void bind(ModelListener* listener)
    {
        modelListener = listener;
    }

    void tick();
    void doAction(uint8_t action);

    uint8_t transport() const { return transportState; }
    int16_t framing() const { return framingPos; }
    uint16_t exposure() const { return exposureLevel; }
    uint8_t inputsPresent() const { return present; }
    bool machineAlive() const { return linkAlive; }
    bool tension() const { return tensionOn; }
    bool lamp() const { return lampOn; }
    uint8_t fpsSet() const;
    uint8_t interlock() const;

    static bool isMoving(uint8_t transport);

protected:
    void setTransport(uint8_t t);
    void step(int8_t frames);
    void controlsChanged();
    void readKeys(uint32_t now);
    void readDials();
    void readMachine(uint32_t now);
    void setTension(bool on);
    void setLamp(bool on);
    void nextFps();
    void pushNeoPixels();
    void blocked(uint8_t why);

    ModelListener* modelListener;

    uint8_t transportState;
    int16_t framingPos;
    uint16_t exposureLevel;

    uint8_t present;
    bool started;
    int32_t lastDialPos[2];
    uint16_t heldKeys;
    uint16_t holdPending;   /* keys pressed whose tap/hold is not decided yet */
    uint32_t keyDownTick[16];

    bool tensionOn;
    bool lampOn;
    uint8_t fpsIndex;       /* into FPS_CHOICES */
    uint8_t lastStopped;    /* transport that was stopped last (TRANSPORT_STOP = none) */
    bool linkAlive;
    uint8_t linkSource;     /* machine_link.source while alive, 0 = none */
    uint32_t lastTelemetry;
};

#endif // MODEL_HPP
