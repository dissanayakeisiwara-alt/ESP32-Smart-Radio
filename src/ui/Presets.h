#pragma once
namespace lcd {
// Display labels for frequencies without RDS. Units are tenths of a MHz.
// Edit this list to match your local presets. Other channels show MANUAL TUNING.
inline const char* fmLabel(int frequency){
  switch(frequency){
    case 985: return "PRESET 04"; // 98.5 MHz in the original HTML example
    default: return "MANUAL TUNING";
  }
}
}
