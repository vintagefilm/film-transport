#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#include "main.h"
#include "machine_link.h"
#include "input_link.h"

/* ------------------------------------------------------------------------
 * Key layout. One line per physical key: what a tap does and what holding
 * the key does (ACT_NONE = the key acts as soon as it is pressed). Keys 1-4
 * are the NeoKey on the left I2C chain, keys 5-8 the one on the right chain.
 * The two boards read as one row, left to right:
 *
 *   (spare)  FAST REV  STEP BACK  PLAY REV/STOP | PLAY/STOP  STEP FWD  FAST FWD  (spare)
 *
 * The table is written in that physical order. If a board is mounted the
 * other way round, set its BOARD_REVERSED entry instead of reordering the table.
 * A running key stops the film when pressed again. Spare keys stay dark.
 *
 * TENSION and the preview LAMP are buttons on the screen only.
 * ---------------------------------------------------------------------- */
namespace
{
struct KeyBinding
{
    uint8_t tap;
    uint8_t hold;
};

const KeyBinding KEY_MAP[] = {
    /* left NeoKey, physical left to right */
    { Model::ACT_NONE, Model::ACT_NONE },       /* spare */
    { Model::ACT_FAST_REV, Model::ACT_NONE },
    { Model::ACT_STEP_REV, Model::ACT_NONE },
    { Model::ACT_PLAY_REV_PAUSE, Model::ACT_NONE },
    /* right NeoKey, physical left to right */
    { Model::ACT_PLAY_PAUSE, Model::ACT_NONE },
    { Model::ACT_STEP_FWD, Model::ACT_NONE },
    { Model::ACT_FAST_FWD, Model::ACT_NONE },
    { Model::ACT_NONE, Model::ACT_NONE },       /* spare */
};
const uint8_t KEY_COUNT = sizeof(KEY_MAP) / sizeof(KEY_MAP[0]) < INPUT_MAX_KEYS ? sizeof(KEY_MAP) / sizeof(KEY_MAP[0]) : INPUT_MAX_KEYS;

/* true = that board is turned round, so its key 1 is on the right */
const bool BOARD_REVERSED[INPUT_MAX_KEY_BOARDS] = { false, false, false };

/* The binding for hardware key i (board i / 4, key i % 4 on that board). */
const KeyBinding& keyBinding(uint8_t i)
{
    uint8_t board = (uint8_t)(i / 4), pos = (uint8_t)(i % 4);
    if (BOARD_REVERSED[board])
    {
        pos = (uint8_t)(3 - pos);
    }
    return KEY_MAP[board * 4 + pos];
}

const uint32_t HOLD_MS = 450;          /* longer than this is a hold */
const int16_t FRAMING_STEP = 1;        /* per encoder detent */
const int16_t EXPOSURE_STEP = 10;      /* 1.0 % per encoder detent */

/* Turning a dial quickly moves it further. */
int32_t accelerate(int32_t detents)
{
    int32_t a = detents < 0 ? -detents : detents;
    return a >= 3 ? detents * 5 : detents;
}
}

namespace
{
/* The transport a key runs (TRANSPORT_STOP for keys that do not run one). */
uint8_t lookTransport(uint8_t action)
{
    switch (action)
    {
    case Model::ACT_PLAY_PAUSE:
    case Model::ACT_PLAY_FWD:     return TRANSPORT_PLAY;
    case Model::ACT_PLAY_REV_PAUSE:
    case Model::ACT_PLAY_REV:     return TRANSPORT_PLAY_REV;
    case Model::ACT_FAST_FWD:     return TRANSPORT_FAST_FWD;
    case Model::ACT_FAST_REV:     return TRANSPORT_FAST_REV;
    default:                      return TRANSPORT_STOP;
    }
}
}

uint8_t Model::lookFor(uint8_t action, uint8_t transport, uint8_t stoppedFrom)
{
    if (action == ACT_NONE)
    {
        return LOOK_OFF;
    }
    uint8_t t = lookTransport(action);
    if (t == TRANSPORT_STOP)
    {
        return LOOK_REST;     /* step keys */
    }
    if (t == transport)
    {
        return LOOK_RUN;
    }
    return t == stoppedFrom ? LOOK_STOPPED : LOOK_REST;
}

Model::Model()
    : modelListener(0), transportState(TRANSPORT_STOP),
      framingPos(0), exposureLevel(500), present(0), started(false),
      heldKeys(0), holdPending(0), tensionOn(false), lampOn(false), fpsIndex(4), lastStopped(TRANSPORT_STOP), linkAlive(false), linkSource(0), lastTelemetry(0)
{
    lastDialPos[0] = 0;
    lastDialPos[1] = 0;
    for (uint8_t i = 0; i < 16; i++)
    {
        keyDownTick[i] = 0;
    }
}

bool Model::isMoving(uint8_t t)
{
    return t == TRANSPORT_PLAY || t == TRANSPORT_PLAY_REV || t == TRANSPORT_FAST_FWD || t == TRANSPORT_FAST_REV;
}

void Model::tick()
{
    uint32_t now = HAL_GetTick();
    machine_link.ui_ticks++;

    /* An action written over ST-LINK goes through the same path as a key. */
    uint8_t dbg = machine_link.debug_action;
    if (dbg)
    {
        machine_link.debug_action = 0;
        doAction(dbg);
    }

    readMachine(now);

    if (input_link.magic != 0x494E5054UL)
    {
        return;   /* input task not running yet */
    }

    if (!started)
    {
        started = true;
        lastDialPos[0] = input_link.dial_pos[0];
        lastDialPos[1] = input_link.dial_pos[1];
        present = input_link.present;
        if (modelListener)
        {
            modelListener->inputsChanged(present);
        }
        controlsChanged();
        setTransport(transportState);
    }

    if (input_link.present != present)
    {
        present = input_link.present;
        if (modelListener)
        {
            modelListener->inputsChanged(present);
        }
        pushNeoPixels();
    }

    readKeys(now);
    readDials();
}

void Model::readKeys(uint32_t now)
{
    __disable_irq();
    uint16_t presses = input_link.key_presses;
    input_link.key_presses = 0;
    __enable_irq();
    uint16_t held = input_link.keys;

    for (uint8_t i = 0; i < KEY_COUNT; i++)
    {
        uint16_t bit = (uint16_t)(1u << i);
        const KeyBinding& k = keyBinding(i);

        if (presses & bit)
        {
            if (k.hold == ACT_NONE)
            {
                doAction(k.tap);
            }
            else
            {
                holdPending |= bit;
                keyDownTick[i] = now;
            }
        }

        if (holdPending & bit)
        {
            if (!(held & bit))
            {
                holdPending &= (uint16_t)~bit;   /* let go early: a tap */
                doAction(k.tap);
            }
            else if (now - keyDownTick[i] >= HOLD_MS)
            {
                holdPending &= (uint16_t)~bit;   /* still down: a hold */
                doAction(k.hold);
            }
        }
    }

    if (held != heldKeys)
    {
        heldKeys = held;
        pushNeoPixels();
    }
}

void Model::readDials()
{
    __disable_irq();
    uint8_t dialPresses = input_link.dial_presses;
    input_link.dial_presses = 0;
    int32_t posA = input_link.dial_pos[0];
    int32_t posB = input_link.dial_pos[1];
    __enable_irq();

    int32_t dA = posA - lastDialPos[0];
    int32_t dB = posB - lastDialPos[1];
    lastDialPos[0] = posA;
    lastDialPos[1] = posB;
    bool changed = false;

    if (dA != 0)
    {
        int32_t f = framingPos + accelerate(dA) * FRAMING_STEP;
        framingPos = (int16_t)(f < -FRAMING_LIMIT ? -FRAMING_LIMIT : f > FRAMING_LIMIT ? FRAMING_LIMIT : f);
        changed = true;
    }
    if (dB != 0)
    {
        int32_t e = (int32_t)exposureLevel + accelerate(dB) * EXPOSURE_STEP;
        exposureLevel = (uint16_t)(e < 0 ? 0 : e > EXPOSURE_MAX ? EXPOSURE_MAX : e);
        changed = true;
    }
    if (dialPresses & 0x01u)
    {
        framingPos = 0;              /* push dial A: centre the frame */
        changed = true;
    }
    if (dialPresses & 0x02u)
    {
        exposureLevel = 500;         /* push dial B: back to 50 % */
        changed = true;
    }
    if (changed)
    {
        controlsChanged();
    }
}

void Model::readMachine(uint32_t now)
{
    bool alive = machine_link.rx_frames != 0 && (now - machine_link.last_rx_tick) < LINK_LOSS_MS;
    if (alive && machine_link.echo_seen && (now - machine_link.echo_tick) >= LINK_LOSS_MS)
    {
        alive = false;   /* we hear the machine, but it has stopped hearing us */
    }
    uint32_t count = machine_link.telemetry_count;
    bool first = machine_link.ui_ticks == 1;
    uint8_t source = alive ? machine_link.source : 0;
    if (alive != linkAlive || source != linkSource || first)
    {
        /* Link lost, or a different machine (767 <-> PC stand-in) took over:
         * stop, and stay stopped. The machine that answers next gets STOP,
         * not the old PLAY, so nothing starts again until someone presses a
         * key. A step or counter reset still waiting to go out is dropped. */
        bool lost = !alive && linkAlive;
        bool switched = alive && linkAlive && source != linkSource;
        if (lost || switched)
        {
            if (isMoving(transportState))
            {
                setTransport(TRANSPORT_STOP);
            }
            __disable_irq();
            machine_link.step_request = 0;
            machine_link.reset_request = 0;
            __enable_irq();
        }
        linkAlive = alive;
        linkSource = source;
        board_led_set(0, alive);    /* LD1 green: machine answering */
        board_led_set(2, !alive);   /* LD3 red: no machine          */
        if (modelListener)
        {
            modelListener->machineLinkChanged(alive);
        }
    }
    if (count != lastTelemetry || first)
    {
        lastTelemetry = count;
        if (modelListener)
        {
            modelListener->telemetryUpdated(machine_link.frame, machine_link.fps_x100,
                                            machine_link.flags, machine_link.machine_transport);
        }
    }
}

/* The film may only move with tension on and the preview lamp off. */
uint8_t Model::interlock() const
{
    /* No (two-way) link: the screen can't confirm anything, so nothing moves,
     * even if the motor board can still hear us. */
    if (!linkAlive)
    {
        return BLOCK_NO_LINK;
    }
    if (!tensionOn)
    {
        return BLOCK_NO_TENSION;
    }
    if (lampOn)
    {
        return BLOCK_LAMP_ON;
    }
    return BLOCK_NONE;
}

void Model::blocked(uint8_t why)
{
    if (modelListener)
    {
        modelListener->transportBlocked(why);
    }
}

void Model::doAction(uint8_t action)
{
    switch (action)
    {
    case ACT_STOP:
        setTransport(TRANSPORT_STOP);
        return;
    case ACT_TENSION:
        setTension(!tensionOn);
        return;
    case ACT_LAMP:
        setLamp(!lampOn);
        return;
    case ACT_FPS:
        nextFps();
        return;
    case ACT_COUNTER_RESET:
        if (!linkAlive)
        {
            blocked(BLOCK_NO_LINK);       /* a reset sent later would zero the wrong frame */
            return;
        }
        machine_link.reset_request = 1;   /* the motor board keeps the count */
        return;
    /* pressing the key of what is running stops it (always allowed) */
    case ACT_PLAY_PAUSE:
    case ACT_PLAY_FWD:
    case ACT_PLAY_REV_PAUSE:
    case ACT_PLAY_REV:
    case ACT_FAST_FWD:
    case ACT_FAST_REV:
        if (transportState == lookTransport(action))
        {
            setTransport(TRANSPORT_STOP);
            return;
        }
        break;
    case ACT_NONE:
        return;
    default:
        break;
    }

    /* everything below moves the film */
    uint8_t block = interlock();
    if (block != BLOCK_NONE)
    {
        blocked(block);
        return;
    }

    switch (action)
    {
    case ACT_PLAY_PAUSE:
    case ACT_PLAY_FWD:
        setTransport(TRANSPORT_PLAY);
        break;
    case ACT_PLAY_REV_PAUSE:
    case ACT_PLAY_REV:
        setTransport(TRANSPORT_PLAY_REV);
        break;
    case ACT_FAST_FWD:
        setTransport(TRANSPORT_FAST_FWD);
        break;
    case ACT_FAST_REV:
        setTransport(TRANSPORT_FAST_REV);
        break;
    case ACT_STEP_FWD:
        step(1);
        break;
    case ACT_STEP_REV:
        step(-1);
        break;
    case ACT_FWD:
        if (isMoving(transportState)) setTransport(TRANSPORT_PLAY);
        else step(1);
        break;
    case ACT_REV:
        if (isMoving(transportState)) setTransport(TRANSPORT_PLAY_REV);
        else step(-1);
        break;
    default:
        break;
    }
}
void Model::setTransport(uint8_t t)
{
    if (t >= TRANSPORT_COUNT)
    {
        return;
    }
    if (isMoving(transportState) && !isMoving(t))
    {
        lastStopped = transportState;   /* its key turns red */
    }
    else if (isMoving(t))
    {
        lastStopped = TRANSPORT_STOP;
    }
    transportState = t;
    machine_link.transport = t;
    machine_link.panel_version++;
    board_led_set(1, isMoving(t));   /* LD2 blue: moving */
    if (modelListener)
    {
        modelListener->transportChanged(t, 0);
    }
    pushNeoPixels();
}

void Model::step(int8_t frames)
{
    if (isMoving(transportState))
    {
        setTransport(TRANSPORT_STOP);
    }
    __disable_irq();
    int16_t s = (int16_t)(machine_link.step_request + frames);
    machine_link.step_request = (int8_t)(s > 100 ? 100 : s < -100 ? -100 : s);
    __enable_irq();
    if (modelListener)
    {
        modelListener->transportChanged(transportState, frames);
    }
}

void Model::controlsChanged()
{
    machine_link.framing = framingPos;
    machine_link.exposure = exposureLevel;
    machine_link.panel_version++;
    if (modelListener)
    {
        modelListener->controlsChanged(framingPos, exposureLevel);
    }
    pushNeoPixels();
}

void Model::setTension(bool on)
{
    tensionOn = on;
    if (!on && isMoving(transportState))
    {
        setTransport(TRANSPORT_STOP);   /* no tension: the film must not move */
    }
    machine_link.panel_flags = on ? (uint8_t)(machine_link.panel_flags | ML_PANEL_TENSION)
                                  : (uint8_t)(machine_link.panel_flags & ~ML_PANEL_TENSION);
    machine_link.panel_version++;
    if (modelListener)
    {
        modelListener->tensionChanged(on);
    }
}

void Model::setLamp(bool on)
{
    lampOn = on;
    if (on && isMoving(transportState))
    {
        setTransport(TRANSPORT_STOP);   /* preview lamp on: the machine stands still */
    }
    machine_link.panel_flags = on ? (uint8_t)(machine_link.panel_flags | ML_PANEL_PREVIEW_LAMP)
                                  : (uint8_t)(machine_link.panel_flags & ~ML_PANEL_PREVIEW_LAMP);
    machine_link.panel_version++;
    if (modelListener)
    {
        modelListener->lampChanged(on);
    }
}
static const uint8_t FPS_CHOICES[] = LINK_FPS_CHOICES;
static const uint8_t FPS_CHOICE_COUNT = sizeof(FPS_CHOICES) / sizeof(FPS_CHOICES[0]);

uint8_t Model::fpsSet() const
{
    return FPS_CHOICES[fpsIndex];
}

/* The run speed the operator wants. Each press steps to the next choice and
 * wraps round; the machine runs PLAY at this speed if it can. */
void Model::nextFps()
{
    fpsIndex = (uint8_t)((fpsIndex + 1) % FPS_CHOICE_COUNT);
    machine_link.fps_set = FPS_CHOICES[fpsIndex];
    machine_link.panel_version++;
    if (modelListener)
    {
        modelListener->fpsSetChanged(FPS_CHOICES[fpsIndex]);
    }
}

void Model::pushNeoPixels()
{
    /* white at rest, green while running, red once stopped; a step key is
     * green while it is held down; spare keys stay dark */
    static const uint32_t LOOK_RGB[4] = { 0x000000u, 0x303030u, 0x00B000u, 0xB00000u };
    for (uint8_t i = 0; i < INPUT_MAX_KEYS; i++)
    {
        uint8_t a = i < KEY_COUNT ? keyBinding(i).tap : (uint8_t)ACT_NONE;
        uint8_t look = lookFor(a, transportState, lastStopped);
        if (look == LOOK_REST && (heldKeys & (1u << i)))
        {
            look = LOOK_RUN;
        }
        input_link.key_rgb[i] = LOOK_RGB[look];
    }    /* dial A: cyan, dial B: warm white as bright as the exposure */
    input_link.dial_rgb[0] = framingPos == 0 ? 0x003030u : 0x00A0A0u;
    uint32_t e = (uint32_t)exposureLevel * 160u / EXPOSURE_MAX;
    input_link.dial_rgb[1] = (e << 16) | ((e * 3 / 4) << 8) | (e / 3);
    input_link.rgb_version++;
}