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
}

void Menu::draw() {
    if (_labels.empty()) return;
    int count = _labels.size();
    int w = _tft.width(), h = _tft.height();
    _rowH = h / count;
    _tft.fillScreen(TFT_BLACK);
    _tft.setTextSize(2);
    _tft.setTextDatum(MC_DATUM);
    for (int i = 0; i < count; ++i) {
        if (i == _pos) _tft.fillRect(0, i*_rowH, w, _rowH, TFT_DARKGREEN);
        _tft.drawString(_labels[i], w/2, i*_rowH + _rowH/2);
    }
}

void Menu::next() { setPosition(_pos + 1); draw(); }
void Menu::prev() { setPosition(_pos - 1); draw(); }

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