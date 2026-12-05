//
//  Copyright (c) 1994, 1995, 2006 by Mike Romberg ( mike.romberg@noaa.gov )
//
//  This file may be distributed under terms of the GPL
//

#ifndef _XOSVIEW_H_
#define _XOSVIEW_H_

#include "xwin.h"
#include "Xrm.h"  //  For Xrm resource manager class.
#include <stdio.h>

/*  Take at most n samples per second (default of 10)  */
extern double MAX_SAMPLES_PER_SECOND;

class Meter;

struct GrosviewTheme {
  unsigned long barBg;
  unsigned long barShadow;
  unsigned long barHighlight;
  unsigned long barFrame;
  unsigned long grid;
  unsigned long tick;
  unsigned long title;
  unsigned long legend;
  unsigned long header;
  unsigned long maxColor;
  unsigned long limColor;
  unsigned long idleColor;
  unsigned long defaultAquamarine;
  unsigned long boxBlack;
  unsigned long boxWhite;

  bool showHeader;
  bool bevel;
  bool swatches;
  bool showScale;
  int ticks;
  bool showPeaks;
  double peakDecay;
  int peakHold;
  bool showLimits;
  double defaultLimit;
  bool numericBoxes;
  bool forceGraph;

  int headerH;
  int bevelSize;
  int titleRowH;
  int scaleRowH;
  int slotSpacing;
  int boxColW;
  bool drawTicks;
  bool drawAxisLabels;
};

class XOSView : public XWin {
public:
  XOSView( const char* instName, int argc, char *argv[] );
  ~XOSView( void );

  void figureSize ( void );
  void resize( void );
  void draw ( void );
  void run( void );
  const char *winname( void );

  // used by meter makers
  int xoff(void) const { return xoff_; }
  int newypos( void );
  bool isGrosview(void) const { return grosview_; }
  const GrosviewTheme &gvTheme(void) const { return gv_; }

  enum windowVisibilityState { FULLY_VISIBLE, PARTIALLY_VISIBILE, OBSCURED };
  enum windowVisibilityState getWindowVisibilityState(void) { return windowVisibility; }

protected:

  Xrm xrm;
  void checkArgs (int argc, char** argv) const;
  class MeterNode {
  public:
    MeterNode( Meter *fm ) { meter_ = fm;  next_ = NULL; }

    Meter *meter_;
    MeterNode *next_;
  };

  MeterNode *meters_;

  int caption_, legend_, xoff_, yoff_, nummeters_, usedlabels_;
  int hmargin_, vmargin_, vspacing_;
  unsigned long sleeptime_, usleeptime_;
  bool grosview_;
  GrosviewTheme gv_;

  void drawGrosviewChrome( void );

  void usleep_via_select( unsigned long usec );
  void addmeter( Meter *fm );
  void checkMeterResources( void );

  int findx( void );
  int findy( void );
  void dolegends( void );

  void checkOverallResources();
  void resizeEvent( XConfigureEvent &event );
  void exposeEvent( XExposeEvent &event );
  void keyPressEvent( XKeyEvent &event );
  void visibilityEvent( XVisibilityEvent &event );
  void unmapEvent( XUnmapEvent &event);
  void checkVersion(int argc, char *argv[]) const;

private:

  bool _deferred_resize;
  bool _deferred_redraw;
  enum windowVisibilityState windowVisibility;
};

#ifdef DEBUG
#define XOSDEBUG(...) { \
  fprintf(stderr, "%s:%d: ", __func__, __LINE__); \
  fprintf(stderr, __VA_ARGS__); \
}
#else
#define XOSDEBUG(...)
#endif

#endif
