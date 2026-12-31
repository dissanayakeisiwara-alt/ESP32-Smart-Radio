#pragma once
#include "Canvas.h"
namespace lcd
{
  namespace bar
  {
    constexpr int Height = 12, Baseline = 9, TitleX = 2,
                  BatteryX = 116, VolumeX = 30, Right = 126;

    constexpr int ClockRight = BatteryX - 2;
    constexpr int ClockX = ClockRight - 8 * 5;
    constexpr const char *Menu = "Menu", *Settings = "Settings", *Stations = "Stations",
                         *Delete = "Delete", *EQ = "EQ", *Wifi = "Wi-Fi", *Help = "Help", *Info = "Info";
  }
  inline void header(Canvas c, const State &s, const char *title = nullptr)
  {
    using namespace bar;
    const auto face = font::status;
    if (title)
    {
      // Known navigation titles use compact labels. Bound any future title.
      int end = TitleX + font::width(face, title);
      c.text(title, TitleX, Baseline, face, TitleX, end < VolumeX ? end : VolumeX - 1);
    }
    else if (s.mode == FM)
    {
      c.icon(1, 1, "0000001100/0000110000/0011000000/1111111111/1000000001/1011101101/1011100001/1000001101/1111111111");
      for (int i = 0; i < 4; i++)
      {
        int h = i < s.signal ? 2 + i * 2 : 1;
        c.box(14 + i * 3, 10 - h, 2, h);
      }
    }
    else
    {
      if (s.mode == BT)
        c.icon(2, 1, "0001000/0001100/1001010/0101100/0011000/0101100/1001010/0001100/0001000");
      else
        c.icon(1, 1, "00011111000/01100000110/10001110001/00110001100/01000000010/00001110000/00010001000/00000000000/00000100000");
      if (!s.online)
        c.text("X", 16, Baseline, face);
      else if (s.playing)
        c.icon(16, 2, "1000/1100/1110/1111/1110/1100/1000");
      else
      {
        c.box(15, 2, 2, 7);
        c.box(19, 2, 2, 7);
      }
    }
    // No battery sensor. Only the simulator can supply a fill level.
    c.box(BatteryX, 2, 10, 7);
    c.box(BatteryX + 1, 3, 8, 5, false);
    c.box(BatteryX + 10, 4, 1, 3);
#ifndef ARDUINO
    if (s.batteryPercent > 0)
      c.box(BatteryX + 1, 3, (s.batteryPercent * 8 + 50) / 100, 5);
#endif
    char volume[] = "VOL:00";
    int value = s.muted ? 0 : s.volume;
    if (value < 10)
    {
      volume[4] = '0' + value;
      volume[5] = 0;
    }
    else
      pairDigits(volume + 4, value);
    c.text(volume, VolumeX, Baseline, face, VolumeX, ClockX);

    // Match Settings: unpadded 12-hour hour, one space before AM/PM.
    char time[] = "00:00 PM";
    pairDigits(time, s.use24 ? s.hour : (s.hour + 11) % 12 + 1);
    pairDigits(time + 3, s.minute);
    if (s.use24)
      time[5] = 0;
    else
    {
      if (time[0] == '0')
        time[0] = ' ';
      if (s.hour < 12)
        time[6] = 'A';
    }
    c.text(time, ClockRight - font::width(face, time),
           Baseline, face, ClockX, ClockRight);
    c.box(0, Height - 1, 128, 1);
  }
  inline void standbyClock(Canvas c, const State &s, bool valid = true)
  {
    char time[] = "--:--";
    if (valid)
    {
      pairDigits(time, s.use24 ? s.hour : ((s.hour + 11) % 12 + 1));
      pairDigits(time + 3, s.minute);
    }
    int w = font::width(font::standby, time);
    bool ap = valid && !s.use24;
    int x = (128 - w - (ap ? font::width(font::meridiem, "AM") + 4 : 0)) / 2;
    c.text(time, x, 41, font::standby);
    if (ap)
      c.text(s.hour >= 12 ? "PM" : "AM", x + w + 4, 41, font::meridiem);
  }
}
