#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#include "main.h"
#include "pc_link.h"

/* No line from the PC for this long and the status shows NO DATA. */
static const uint32_t LINK_TIMEOUT_MS = 3000;

Model::Model() : modelListener(0), leds(0), lastLines(0), linkAlive(false)
{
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
}
