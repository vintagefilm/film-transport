#ifndef SCREEN1PRESENTER_HPP
#define SCREEN1PRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class Screen1View;

class Screen1Presenter : public touchgfx::Presenter, public ModelListener
{
public:
    Screen1Presenter(Screen1View& v);

    virtual void activate();
    virtual void deactivate();

    virtual ~Screen1Presenter() {}

    /* From the model */
    virtual void pcStatsUpdated(uint8_t cpu, uint8_t ram, uint8_t hh, uint8_t mm, uint8_t ss);
    virtual void pcLinkChanged(bool alive);
    virtual void ledsChanged(uint8_t mask);
    virtual void controlsChanged(uint16_t hue, uint8_t zoom, uint8_t mode, bool rainbow);
    virtual void inputsChanged(uint8_t present);

    /* From the view: tile 0..2 switch LD1..LD3, tile 3 changes the colour mode */
    void tilePressed(uint8_t index);

private:
    Screen1Presenter();

    Screen1View& view;
};

#endif // SCREEN1PRESENTER_HPP
