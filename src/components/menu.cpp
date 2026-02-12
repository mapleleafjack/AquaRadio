#include "menu.h"

Menu::Menu(TFT_eSPI &tft)
  : _tft(tft)
{}

void Menu::addItem(const char *label, Callback action) {
    _labels.push_back(label);
    _actions.push_back(std::move(action));
}

void Menu::clear() {
    _labels.clear();
    _actions.clear();
    _pos = 0;
    _winStart = 0;
    _needsFullRedraw = true;
}

static constexpr int kTopMargin = 4;

void Menu::drawRow(int screenRow, int itemIdx, bool selected) {
    int w = _tft.width();
    int y = kTopMargin + screenRow * _rowH;
    uint16_t bg = selected ? TFT_DARKGREEN : TFT_BLACK;
    _tft.fillRect(0, y, w, _rowH, bg);
    _tft.setTextSize(1);
    _tft.setTextDatum(TL_DATUM);
    _tft.setTextColor(TFT_WHITE, bg);
    _tft.drawString(_labels[itemIdx], 4, y + 1);
}

void Menu::draw(bool full) {
    if (_labels.empty()) return;
    if (_needsFullRedraw) full = true;
    int count = _labels.size();
    int w = _tft.width(), h = _tft.height();
    _maxVisible = (h - kTopMargin) / _rowH;
    if (_maxVisible > count) _maxVisible = count;

    if (_pos < _winStart) _winStart = _pos;
    if (_pos >= _winStart + _maxVisible) _winStart = _pos - _maxVisible + 1;

    if (full) {
        _tft.fillScreen(TFT_BLACK);
        for (int r = 0; r < _maxVisible; ++r)
            drawRow(r, _winStart + r, (_winStart + r) == _pos);
        _prevPos = _pos;
        _needsFullRedraw = false;
        return;
    }

    int oldWin = _winStart;
    if (_pos < _winStart) _winStart = _pos;
    if (_pos >= _winStart + _maxVisible) _winStart = _pos - _maxVisible + 1;
    if (oldWin != _winStart) {
        for (int r = 0; r < _maxVisible; ++r)
            drawRow(r, _winStart + r, (_winStart + r) == _pos);
    } else {
        if (_prevPos >= _winStart && _prevPos < _winStart + _maxVisible && _prevPos != _pos)
            drawRow(_prevPos - _winStart, _prevPos, false);
        drawRow(_pos - _winStart, _pos, true);
    }
    _prevPos = _pos;
}

void Menu::next() { setPosition(_pos + 1); }
void Menu::prev() { setPosition(_pos - 1); }

void Menu::select() {
    if (_pos < _actions.size() && _actions[_pos])
        _actions[_pos]();
}

void Menu::setPosition(int pos) {
    if (_labels.empty()) return;
    int n = _labels.size();
    _pos = (pos % n + n) % n;
}

int Menu::getPosition() const { return _pos; }