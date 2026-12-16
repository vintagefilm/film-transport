#include <gui/screen1_screen/Screen1View.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>

Screen1Presenter::Screen1Presenter(Screen1View& v)
    : view(v)
{

}

void Screen1Presenter::activate()
{
    view.showLeds(model->ledMask());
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

void Screen1Presenter::ledButtonPressed(uint8_t index)
{
    model->toggleLed(index);
}
