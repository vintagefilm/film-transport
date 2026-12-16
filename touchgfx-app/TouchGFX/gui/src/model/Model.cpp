#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#include "main.h"
#include "pc_link.h"
#include "input_link.h"

/* No line from the PC for this long and the status shows NO DATA. */
static const uint32_t LINK_TIMEOUT_MS = 3000;
static const uint16_t HUE_STEP = 10;   /* degrees per encoder detent */
static const uint8_t ZOOM_STEP = 5;    /* percent per encoder detent */
static const uint8_t ZOOM_MIN = 10;

Model::Model()
    : modelListener(0), leds(0), lastLines(0), linkAlive(false),
      hueDeg(200), zoomPct(100), modeIndex(0), rainbowOn(false), present(0), started(false), heldKeys(0)
{
    lastDialPos[0] = 0;
    lastDialPos[1] = 0;
}

uint32_t Model::hueToRgb(uint16_t hue)
{
    hue %= 360;
    uint8_t sector = (uint8_t)(hue / 60);
    uint8_t rise = (uint8_t)((hue % 60) * 255 / 60);
    uint8_t fall = (uint8_t)(255 - rise);
    uint8_t r, g, b;
    switch (sector)
    {
    case 0:  r = 255;  g = rise; b = 0;    break;
    case 1:  r = fall; g = 255;  b = 0;    break;
    case 2:  r = 0;    g = 255;  b = rise; break;
    case 3:  r = 0;    g = fall; b = 255;  break;
    case 4:  r = rise; g = 0;    b = 255;  break;
    default: r = 255;  g = 0;    b = fall; break;
    }
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

/* NeoPixels are blinding at full power: divide each channel by 2^shift. */
static uint32_t dim(uint32_t rgb, uint8_t shift)
{
    uint32_t r = ((rgb >> 16) & 0xFFu) >> shift;
    uint32_t g = ((rgb >> 8) & 0xFFu) >> shift;
    uint32_t b = (rgb & 0xFFu) >> shift;
    return (r << 16) | (g << 8) | b;
}

void Model::tick()
{
    pc_link.ui_ticks++;

    /* A button "press" written over ST-LINK goes through the same path as touch. */
    uint8_t dbg = pc_link.debug_press;
    if (dbg >= 1 && dbg <= 3)
    {
        pc_link.debug_press = 0;
        toggleLed(dbg - 1);
    }

    uint32_t lines = pc_link.lines;
    if (lines != lastLines)
    {
        lastLines = lines;
        if (modelListener)
        {
            modelListener->pcStatsUpdated(pc_link.cpu, pc_link.ram, pc_link.hh, pc_link.mm, pc_link.ss);
        }
    }

    bool alive = lines != 0 && (HAL_GetTick() - pc_link.last_tick) < LINK_TIMEOUT_MS;
    if (alive != linkAlive || pc_link.ui_ticks == 1)
    {
        linkAlive = alive;
        if (modelListener)
        {
            modelListener->pcLinkChanged(alive);
        }
    }

    /* ---- I2C keys and dials ---- */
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

    if (input_link.keys != heldKeys)
    {
        heldKeys = input_link.keys;
        pushNeoPixels();
    }

    __disable_irq();
    uint8_t keyPresses = input_link.key_presses;
    input_link.key_presses = 0;
    uint8_t dialPresses = input_link.dial_presses;
    input_link.dial_presses = 0;
    int32_t posA = input_link.dial_pos[0];
    int32_t posB = input_link.dial_pos[1];
    __enable_irq();

    for (uint8_t i = 0; i < 3; i++)
    {
        if (keyPresses & (1u << i))
        {
            toggleLed(i);
        }
    }
    if (keyPresses & 0x08u)
    {
        nextMode();
    }

    bool changed = false;
    int32_t dA = posA - lastDialPos[0];
    int32_t dB = posB - lastDialPos[1];
    lastDialPos[0] = posA;
    lastDialPos[1] = posB;

    if (dA != 0)
    {
        int32_t h = ((int32_t)hueDeg + dA * HUE_STEP) % 360;
        hueDeg = (uint16_t)(h < 0 ? h + 360 : h);
        changed = true;
    }
    if (dB != 0)
    {
        int32_t z = (int32_t)zoomPct + dB * ZOOM_STEP;
        zoomPct = (uint8_t)(z < ZOOM_MIN ? ZOOM_MIN : z > 100 ? 100 : z);
        changed = true;
    }
    if (dialPresses & 0x01u)
    {
        rainbowOn = !rainbowOn;   /* press dial A: let the hue run by itself */
        changed = true;
    }
    if (dialPresses & 0x02u)
    {
        zoomPct = 100;            /* press dial B: zoom back out */
        changed = true;
    }
    if (rainbowOn && (pc_link.ui_ticks & 1u))
    {
        hueDeg = (uint16_t)((hueDeg + 2) % 360);
        changed = true;
    }

    if (changed)
    {
        controlsChanged();
    }
}

void Model::controlsChanged()
{
    if (modelListener)
    {
        modelListener->controlsChanged(hueDeg, zoomPct, modeIndex, rainbowOn);
    }
    pushNeoPixels();
}

void Model::pushNeoPixels()
{
    static const uint32_t ledRgb[3] = { 0x00FF40u, 0x2060FFu, 0xFF1010u };
    uint32_t hueRgb = hueToRgb(hueDeg);
    for (uint8_t i = 0; i < 3; i++)
    {
        input_link.key_rgb[i] = isLedOn(i) ? dim(ledRgb[i], 1) : dim(ledRgb[i], 4);
    }
    input_link.key_rgb[3] = dim(hueRgb, 1);
    /* a key glows white while it is held down */
    for (uint8_t i = 0; i < 4; i++)
    {
        if (heldKeys & (1u << i))
        {
            input_link.key_rgb[i] = 0x707070u;
        }
    }
    input_link.dial_rgb[0] = dim(hueRgb, 2);
    uint32_t z = (uint32_t)zoomPct * 160u / 100u;   /* brighter = zoomed out */
    input_link.dial_rgb[1] = (z << 16) | ((z / 3) << 8);
    input_link.rgb_version++;
}

void Model::toggleLed(uint8_t index)
{
    if (index > 2)
    {
        return;
    }
    leds ^= (uint8_t)(1u << index);
    board_led_set(index, isLedOn(index));
    pc_link.presses++;
    if (modelListener)
    {
        modelListener->ledsChanged(leds);
    }
    pushNeoPixels();
}

void Model::nextMode()
{
    modeIndex = (uint8_t)((modeIndex + 1) % MODE_COUNT);
    pc_link.presses++;
    controlsChanged();
}
