#pragma once
// ProFont's monospaced advance equals the native cell width. Coordinates
// passed to text renderers are U8g2 baselines on both targets.
namespace lcd {
inline int length(const char* s){int n=0;while(s[n])++n;return n;}
namespace font {
#ifdef ARDUINO
struct Face {
  const unsigned char* data;
  int advance()const{return data[9];}
};
constexpr Face p10{u8g2_font_profont10_mf},p12{u8g2_font_profont12_mr},
               p15{u8g2_font_profont15_mr},p22{u8g2_font_profont22_mn},
               p29{u8g2_font_profont29_mn};
#else
#include "../../preview/build/profont.h"
struct Face {
  const void* rows;
  int cell,height,ascent;
  int advance()const{return cell;}
  unsigned row(unsigned ch,int y)const{
    if(cell>8 && ch!=' ' && (ch<42 || ch>58))ch=' ';
    unsigned index=(cell>8 && ch!=' '?ch-41:ch-32)*height+y;
    return cell>8?static_cast<const unsigned short*>(rows)[index]:
                  static_cast<const unsigned char*>(rows)[index];
  }
};
#define PROFONT(N) constexpr Face p##N{prof##N,advance##N,rows##N,ascent##N}
PROFONT(10);PROFONT(12);PROFONT(15);PROFONT(22);PROFONT(29);
#undef PROFONT
#endif
constexpr Face menu=p10,dialog=p10,status=p10,meridiem=p10,title=p15,
               station=p15,metadata=p10,timer=p10,channel=p10,frequency=p22,
               unit=p10,rds=p10,radioText=p12,standby=p29,home=p22;
inline int width(Face face,const char* text){return face.advance()*length(text);}
}
}
