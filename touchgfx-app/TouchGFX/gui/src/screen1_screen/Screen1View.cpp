#include <gui/screen1_screen/Screen1View.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/Unicode.hpp>

namespace
{
const uint16_t RAM_BAR_WIDTH = 296;
const touchgfx::colortype offColor()
{
    return touchgfx::Color::getColorFromRGB(40, 52, 84);
}
const touchgfx::colortype onColor(uint8_t index)
{
    switch (index)
    {
    case 0:
        return touchgfx::Color::getColorFromRGB(0, 170, 80);   /* LD1 green */
    case 1:
        return touchgfx::Color::getColorFromRGB(30, 110, 255); /* LD2 blue  */
    default:
        return touchgfx::Color::getColorFromRGB(220, 40, 40);  /* LD3 red   */
    }
}
}

Screen1View::Screen1View()
{

}

void Screen1View::setupScreen()
{
    Screen1ViewBase::setupScreen();

    Unicode::strncpy(clockTextBuffer, "--:--:--", CLOCKTEXT_SIZE);
    Unicode::strncpy(cpuTextBuffer, "--", CPUTEXT_SIZE);
    Unicode::strncpy(ramTextBuffer, "--", RAMTEXT_SIZE);
    Unicode::strncpy(statusTextBuffer, "WAITING", STATUSTEXT_SIZE);
    cpuGraph.clear();
}

void Screen1View::tearDownScreen()
{
    Screen1ViewBase::tearDownScreen();
}

void Screen1View::handleClickEvent(const ClickEvent& evt)
{
    Screen1ViewBase::handleClickEvent(evt);

    if (evt.getType() != ClickEvent::PRESSED)
    {
        return;
    }
    for (uint8_t i = 0; i < 3; i++)
    {
        if (ledButton(i)->getRect().intersect(evt.getX(), evt.getY()))
        {
            presenter->ledButtonPressed(i);
            return;
        }
    }
}

void Screen1View::showPcStats(uint8_t cpu, uint8_t ram, uint8_t hh, uint8_t mm, uint8_t ss)
{
    Unicode::snprintf(clockTextBuffer, CLOCKTEXT_SIZE, "%02d:%02d:%02d", hh, mm, ss);
    clockText.invalidate();

    Unicode::snprintf(cpuTextBuffer, CPUTEXT_SIZE, "%d", cpu);
    cpuText.invalidate();
    cpuGraph.addDataPoint((int)cpu);

    Unicode::snprintf(ramTextBuffer, RAMTEXT_SIZE, "%d", ram);
    ramText.invalidate();
    ramBar.invalidate();
    ramBar.setWidth((int16_t)(RAM_BAR_WIDTH * ram / 100));
    ramBar.invalidate();
}

void Screen1View::showLinkStatus(bool alive)
{
    Unicode::strncpy(statusTextBuffer, alive ? "LIVE" : "NO DATA", STATUSTEXT_SIZE);
    statusText.setColor(alive ? touchgfx::Color::getColorFromRGB(80, 220, 120)
                              : touchgfx::Color::getColorFromRGB(255, 200, 0));
    statusText.invalidate();
}

void Screen1View::showLeds(uint8_t mask)
{
    for (uint8_t i = 0; i < 3; i++)
    {
        bool on = (mask >> i) & 1u;
        ledButton(i)->setColor(on ? onColor(i) : offColor());
        ledButton(i)->invalidate();
        Unicode::strncpy(ledStateBuffer(i), on ? "ON" : "OFF", LEDSTATEGREEN_SIZE);
        ledState(i)->invalidate();
    }
}

touchgfx::Box* Screen1View::ledButton(uint8_t index)
{
    return index == 0 ? &ledButtonGreen : index == 1 ? &ledButtonBlue : &ledButtonRed;
}

touchgfx::TextAreaWithOneWildcard* Screen1View::ledState(uint8_t index)
{
    return index == 0 ? &ledStateGreen : index == 1 ? &ledStateBlue : &ledStateRed;
}

touchgfx::Unicode::UnicodeChar* Screen1View::ledStateBuffer(uint8_t index)
{
    return index == 0 ? ledStateGreenBuffer : index == 1 ? ledStateBlueBuffer : ledStateRedBuffer;
}
