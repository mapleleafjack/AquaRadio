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
    void draw(bool full = true);
    void next();
    void prev();
    void select();
    void setPosition(int pos);
    int  getPosition() const;
    TFT_eSPI & getTft() { return _tft; }

private:
    TFT_eSPI &_tft;
    std::vector<const char*> _labels;
    std::vector<Callback>    _actions;
    int _pos{0}, _prevPos{-1};
    static constexpr int _rowH = 10;
    int _winStart{0};
    int _maxVisible{0};
    bool _needsFullRedraw{true};
    void drawRow(int screenRow, int itemIdx, bool selected);
};
