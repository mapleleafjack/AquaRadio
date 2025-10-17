#pragma once
#include <TFT_eSPI.h>
#include <functional>
#include <vector>

class Menu {
public:
    using Callback = std::function<void()>;
    Menu(TFT_eSPI &tft);
    void addItem(const char *label, Callback action);
    void clear();
    void draw();
    void next();
    void prev();
    void select();
    void setPosition(int pos);
    int  getPosition() const;
    // Expose the TFT reference in case sub‑menus need it
    TFT_eSPI & getTft() { return _tft; }

private:
    TFT_eSPI &_tft;
    std::vector<const char*> _labels;
    std::vector<Callback>    _actions;
    int _pos{0}, _rowH{0};
};
