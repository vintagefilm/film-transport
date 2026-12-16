#include <gui/screen1_screen/Screen1View.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>

Screen1Presenter::Screen1Presenter(Screen1View& v)
    : view(v)
{
}

void Screen1Presenter::activate()
{
    view.showLeds(model->ledMask());
    view.showControls(model->hue(), model->zoom(), model->mode(), model->rainbow());
    view.showInputs(model->inputsPresent());
}

void Screen1Presenter::deactivate()
{
}

void Screen1Presenter::pcStatsUpdated(uint8_t cpu, uint8_t ram, uint8_t hh, uint8_t mm, uint8_t ss)
{
    view.showPcStats(cpu, ram, hh, mm, ss);
}

void Screen1Presenter::pcLinkChanged(bool alive)
{
    view.showLinkStatus(alive);
}

void Screen1Presenter::ledsChanged(uint8_t mask)
{
    view.showLeds(mask);
}

void Screen1Presenter::controlsChanged(uint16_t hue, uint8_t zoom, uint8_t mode, bool rainbow)
{
    view.showControls(hue, zoom, mode, rainbow);
}

void Screen1Presenter::inputsChanged(uint8_t present)
{
    view.showInputs(present);
}

void Screen1Presenter::tilePressed(uint8_t index)
{
    if (index < 3)
    {
        model->toggleLed(index);
    }
    else
    {
        model->nextMode();
    }
}
