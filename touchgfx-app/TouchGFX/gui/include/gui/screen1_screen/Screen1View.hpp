#ifndef SCREEN1VIEW_HPP
#define SCREEN1VIEW_HPP

#include <gui_generated/screen1_screen/Screen1ViewBase.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>

class Screen1View : public Screen1ViewBase
{
public:
    Screen1View();
    virtual ~Screen1View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    virtual void handleClickEvent(const ClickEvent& evt);

    void showPcStats(uint8_t cpu, uint8_t ram, uint8_t hh, uint8_t mm, uint8_t ss);
    void showLinkStatus(bool alive);
    void showLeds(uint8_t mask);

protected:
    touchgfx::Box* ledButton(uint8_t index);
    touchgfx::TextAreaWithOneWildcard* ledState(uint8_t index);
    touchgfx::Unicode::UnicodeChar* ledStateBuffer(uint8_t index);
};

#endif // SCREEN1VIEW_HPP
