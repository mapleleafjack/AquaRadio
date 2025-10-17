#include "dna.h"
#include <math.h>

DNA::DNA(TFT_eSPI* d,int w,int h):tft(d),screenW(w),screenH(h),bgColor(ST7735_BLACK){
  canvas=new TFT_eSprite(tft); canvas->setColorDepth(8);
  canvas->setSwapBytes(false); canvas->createSprite(screenW,screenH);
}
DNA::~DNA(){ if(canvas){canvas->deleteSprite();delete canvas;} }

void DNA::run(float rot,float speedMul,float zoom,const float* amp){
  drawFrame(rot,speedMul,zoom,amp);
}

void DNA::drawFrame(float rot,float speedMul,float zoom,const float* amp){
    canvas->fillSprite(bgColor);
    const int centreX=screenW/2, centreY=screenH/2;
    const int step=int(10*zoom), baseR=int(20*zoom);
    const int num=screenH/step+10;

    if (millis()-lastTwistMs >= 50){
        helixAngle += 0.03f*speedMul;
        lastTwistMs  = millis();
    }

    for (int i = 0; i < num && i < MAX_RUNGS; ++i){
        float level   = amp ? amp[i] : 1.0f;      // 0‥1
        float radius  = baseR * level;
        float a       = helixAngle + i * 0.2f;
        int   x       = int(radius * cosf(a)), y = i*step - (num*step)/2;

        int lX = centreX + int( x*cosf(rot) - y*sinf(rot));
        int lY = centreY + int( x*sinf(rot) + y*cosf(rot));
        int rX = centreX + int(-x*cosf(rot) - y*sinf(rot));
        int rY = centreY + int(-x*sinf(rot) + y*cosf(rot));

        // Skip only if the whole segment is outside on the same side
        if ((lY<0 && rY<0) || (lY>=screenH && rY>=screenH) ||
            (lX<0 && rX<0) || (lX>=screenW && rX>=screenW))
            continue;

        uint16_t c = hsvToRgb(i*0.05f, 1, 1);

        // draw dots only when visible
        if (lX>=0 && lX<screenW && lY>=0 && lY<screenH)
            canvas->fillCircle(lX,lY,2,c);
        if (rX>=0 && rX<screenW && rY>=0 && rY<screenH)
            canvas->fillCircle(rX,rY,2,c);

        canvas->drawLine(lX,lY, rX,rY, c);   // TFT_eSPI clips for us
    }
    canvas->pushSprite(0,0);
}


uint16_t DNA::hsvToRgb(float h,float s,float v) const{
  float r,g,b; int i=int(h*6); float f=h*6-i;
  float p=v*(1-s),q=v*(1-f*s),t=v*(1-(1-f)*s);
  switch(i&5){case 0:r=v;g=t;b=p;break;case 1:r=q;g=v;b=p;break;
    case 2:r=p;g=v;b=t;break;case 3:r=p;g=q;b=v;break;
    case 4:r=t;g=p;b=v;break;default:r=v;g=p;b=q;break;}
  return tft->color565(uint8_t(r*255),uint8_t(g*255),uint8_t(b*255));
}
