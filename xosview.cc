//
//  Copyright (c) 1994, 1995, 2002, 2006 by Mike Romberg ( mike.romberg@noaa.gov )
//
//  This file may be distributed under terms of the GPL
//

#include "xosview.h"
#include "meter.h"
#include "MeterMaker.h"
#if ( defined(XOSVIEW_NETBSD) || defined(XOSVIEW_FREEBSD) || \
      defined(XOSVIEW_OPENBSD) || defined(XOSVIEW_DFBSD) )
# include "kernel.h"
#endif
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <iostream>

static const char * const versionString = "xosview version: Git";

static const char NAME[] = "xosview@";

#if !defined(__GNUC__)

#define MIN(x,y)		\
(				\
    x < y ? x : y		\
)

#define MAX(x,y)		\
(				\
    x > y ? x : y		\
)

#else

#define MIN(x,y)		\
({				\
    const typeof(x) _x = x;	\
    const typeof(y) _y = y;	\
				\
    (void) (&_x == &_y); 	\
				\
    _x < _y ? _x : _y;		\
})

#define MAX(x,y)		\
({				\
    const typeof(x) _x = x;	\
    const typeof(y) _y = y;	\
				\
    (void) (&_x == &_y); 	\
				\
    _x > _y ? _x : _y;		\
})

#endif // sgi

double MAX_SAMPLES_PER_SECOND = 10;

XOSView::XOSView( const char * instName, int argc, char *argv[] ) : XWin(),
						xrm(Xrm("xosview", instName)){
  // save original arguments before calling XrmParseCommand()
  int saved_argc = argc;
  char **saved_argv = new char *[argc + 1];
  for (int i = 0; i < argc; ++i)
    saved_argv[i] = argv[i];
  saved_argv[argc] = NULL;

  // Check for version arguments first.  This allows
  // them to work without the need for a connection
  // to the X server
  checkVersion(argc, argv);

  setDisplayName (xrm.getDisplayName( argc, argv));
  openDisplay();  //  So that the Xrm class can contact the display for its
		  //  default values.
  //  The resources need to be initialized before calling XWinInit, because
  //  XWinInit looks at the geometry resource for its geometry.  BCG
  xrm.loadAndMergeResources (argc, argv, display_);
  XWinInit (argc, argv, NULL, &xrm);
#if 1	//  Don't enable this yet.
  MAX_SAMPLES_PER_SECOND = atof(getResource("samplesPerSec"));
  if (!MAX_SAMPLES_PER_SECOND)
    MAX_SAMPLES_PER_SECOND = 10;
#endif
  usleeptime_ = (unsigned long) (1000000/MAX_SAMPLES_PER_SECOND);
  if (usleeptime_ >= 1000000) {
    /*  The syscall usleep() only takes times less than 1 sec, so
     *  split into a sleep time and a usleep time if needed.  */
    sleeptime_ = usleeptime_ / 1000000;
    usleeptime_ = usleeptime_ % 1000000;
  } else { sleeptime_ = 0; }
#if ( defined(XOSVIEW_NETBSD) || defined(XOSVIEW_FREEBSD) || \
      defined(XOSVIEW_OPENBSD) || defined(XOSVIEW_DFBSD) )
  BSDInit();	/*  Needs to be done before processing of -N option.  */
#endif

  hmargin_  = atoi(getResource("horizontalMargin"));
  vmargin_  = atoi(getResource("verticalMargin"));
  vspacing_ = atoi(getResource("verticalSpacing"));
  hmargin_  = MAX(0, hmargin_);
  vmargin_  = MAX(0, vmargin_);
  vspacing_ = MAX(0, vspacing_);

  checkArgs (argc, argv);  //  Check for any other unhandled args.
  xoff_ = hmargin_;
  yoff_ = 0;
  nummeters_ = 0;
  meters_ = NULL;
  grosview_ = false;
  memset(&gv_, 0, sizeof(gv_));
  name_ = const_cast<char *>("xosview");
  _deferred_resize = true;
  _deferred_redraw = true;
  windowVisibility = OBSCURED;

  //  set up the X events
  addEvent( new Event( this, ConfigureNotify,
		      (EventCallBack)&XOSView::resizeEvent ) );
  addEvent( new Event( this, Expose,
		      (EventCallBack)&XOSView::exposeEvent ) );
  addEvent( new Event( this, KeyPress,
		      (EventCallBack)&XOSView::keyPressEvent ) );
  addEvent( new Event( this, VisibilityNotify,
                      (EventCallBack)&XOSView::visibilityEvent ) );
  addEvent( new Event( this, UnmapNotify,
                      (EventCallBack)&XOSView::unmapEvent ) );

  // add or change the Resources
  MeterMaker mm(this);

  // see if legends are to be used
  checkOverallResources ();

  // add in the meters
  mm.makeMeters();
  for (int i = 1 ; i <= mm.n() ; i++)
    addmeter(mm[i]);

  if (nummeters_ == 0) {
    std::cerr << "No meters were enabled!  Exiting..." << std::endl;
    exit (0);
  }

  //  Have the meters re-check the resources.
  checkMeterResources();

  // determine the width and height of the window then create it
  figureSize();
  init( saved_argc, saved_argv );
  title( winname() );
  iconname( winname() );
  dolegends();
}

void XOSView::checkVersion(int argc, char *argv[]) const
    {
    for (int i = 0 ; i < argc ; i++)
        if (!strncasecmp(argv[i], "-v", 2)
          || !strncasecmp(argv[i], "--version", 10))
            {
            std::cerr << versionString << std::endl;
            exit(0);
            }
    }

void XOSView::figureSize ( void ) {
  if ( grosview_ ) {
    xoff_ = hmargin_ + 2;
    yoff_ = 0;
  } else if ( legend_ ){
    if ( !usedlabels_ )
      xoff_ = textWidth( "XXXXXX" );
    else
      xoff_ = textWidth( "XXXXXXXXXX" );

    yoff_ = caption_ ? textHeight() + textHeight() / 4 : 0;
  }
  static int firsttime = 1;
  if (firsttime) {
    firsttime = 0;
    width_ = findx();
    height_ = findy();
  }
  else
  {
  }
}

void XOSView::checkMeterResources( void ){
  MeterNode *tmp = meters_;

  while ( tmp != NULL ){
    tmp->meter_->checkResources();
    tmp = tmp->next_;
  }
}

int XOSView::newypos( void ){
  return 15 + 25 * nummeters_;
}

void XOSView::dolegends( void ){
  MeterNode *tmp = meters_;
  while ( tmp != NULL ){
    tmp->meter_->docaptions( caption_ );
    tmp->meter_->dolegends( legend_ );
    tmp->meter_->dousedlegends( usedlabels_ );
    tmp = tmp->next_;
  }
}

void XOSView::addmeter( Meter *fm ){
  MeterNode *tmp = meters_;

  if ( meters_ == NULL )
    meters_ = new MeterNode( fm );
  else {
    while ( tmp->next_ != NULL )
      tmp = tmp->next_;
    tmp->next_ = new MeterNode( fm );
  }
  nummeters_++;
}

int XOSView::findx( void ){
  if ( grosview_ )
    return 400;
  if ( legend_ ){
    if ( !usedlabels_ )
      return textWidth( "XXXXXXXXXXXXXXXXXXXXXXXX" );
    else
      return textWidth( "XXXXXXXXXXXXXXXXXXXXXXXXXXXXX" );
  }
  return 80;
}

int XOSView::findy( void ){
  if ( grosview_ ) {
    int hdr = gv_.showHeader ? (textHeight() + 8) : 0;
    int slot = MAX(46, textHeight() + 30);
    int sp = MAX(3, MIN(vspacing_, 6));
    return hdr + 2 * MAX(vmargin_, 4) + nummeters_ * slot + MAX(0, nummeters_ - 1) * sp;
  }
  if ( legend_ )
    return 10 + textHeight() * nummeters_ * ( caption_ ? 2 : 1 );

  return 15 * nummeters_;
}

void XOSView::checkOverallResources() {
  //  Check various resource values.

  //  Set 'off' value.  This is not necessarily a default value --
  //    the value in the defaultXResourceString is the default value.
  usedlabels_ = legend_ = caption_ = 0;

  setFont();

   // use captions
  if ( isResourceTrue("captions") )
      caption_ = 1;

  // use labels
  if ( isResourceTrue("labels") )
      legend_ = 1;

  // use "free" labels
  if ( isResourceTrue("usedlabels") )
      usedlabels_ = 1;

  grosview_ = ( isResourceTrue("grosview") != 0 );
  if ( grosview_ ) {
    setSmallFont( getResourceOrUseDefault("grosviewSmallFont",
                  "xft:Times:bold:italic:pixelsize=11") );
    gv_.barBg        = allocColor( getResourceOrUseDefault("grosviewBarBgColor", "#989898") );
    gv_.barShadow    = allocColor( getResourceOrUseDefault("grosviewBarShadowColor", "#000000") );
    gv_.barHighlight = allocColor( getResourceOrUseDefault("grosviewBarHighlightColor", "#d4d4d4") );
    gv_.barFrame     = allocColor( getResourceOrUseDefault("grosviewBarFrameColor", "#000000") );
    gv_.grid         = allocColor( getResourceOrUseDefault("grosviewGridColor", "#7c7c7c") );
    gv_.tick         = allocColor( getResourceOrUseDefault("grosviewTickColor", "#000000") );
    gv_.title        = allocColor( getResourceOrUseDefault("grosviewTitleColor", "#000000") );
    gv_.legend       = allocColor( getResourceOrUseDefault("grosviewLegendColor", "#000000") );
    gv_.header       = allocColor( getResourceOrUseDefault("grosviewHeaderColor", "#000000") );
    gv_.maxColor     = allocColor( getResourceOrUseDefault("grosviewMaxColor", "#ff2020") );
    gv_.limColor     = allocColor( getResourceOrUseDefault("grosviewLimColor", "#ffffff") );
    gv_.idleColor    = allocColor( getResourceOrUseDefault("grosviewIdleColor", "#989898") );
    gv_.defaultAquamarine = allocColor( "aquamarine" );
    gv_.boxBlack     = allocColor( "#000000" );
    gv_.boxWhite     = allocColor( "#ffffff" );

    gv_.showHeader   = ( isResourceTrue("grosviewHeader") != 0 );
    gv_.bevel        = ( isResourceTrue("grosviewBevel") != 0 );
    gv_.swatches     = ( isResourceTrue("grosviewSwatches") != 0 );
    gv_.showScale    = ( isResourceTrue("grosviewShowScale") != 0 );
    gv_.ticks        = atoi( getResourceOrUseDefault("grosviewTicks", "10") );
    if ( gv_.ticks < 1 ) gv_.ticks = 1;
    if ( gv_.ticks > 20 ) gv_.ticks = 20;
    gv_.showPeaks    = ( isResourceTrue("grosviewShowPeaks") != 0 );
    gv_.peakDecay    = atof( getResourceOrUseDefault("grosviewPeakDecay", "0.98") );
    if ( gv_.peakDecay <= 0.0 ) gv_.peakDecay = 0.0;
    if ( gv_.peakDecay > 1.0 ) gv_.peakDecay = 1.0;
    gv_.peakHold     = atoi( getResourceOrUseDefault("grosviewPeakHold", "25") );
    if ( gv_.peakHold < 0 ) gv_.peakHold = 0;
    gv_.showLimits   = ( isResourceTrue("grosviewShowLimits") != 0 );
    gv_.defaultLimit = atof( getResourceOrUseDefault("grosviewLimit", "0.80") );
    if ( gv_.defaultLimit < 0.0 ) gv_.defaultLimit = 0.0;
    if ( gv_.defaultLimit > 1.0 ) gv_.defaultLimit = 1.0;
    gv_.numericBoxes = ( isResourceTrue("grosviewNumericBoxes") != 0 );
    gv_.forceGraph   = ( isResourceTrue("grosviewGraph") != 0 );
  }
}

const char *XOSView::winname( void ){
  char host[100];
  gethostname( host, 99 );
  host[99] = 0;
  static char name[120];    /*  We return a pointer to this,
                                so it can't be local.  */
  snprintf( name, 120, "%s%s", NAME, host);
  //  Allow overriding of this name through the -title option.
  return getResourceOrUseDefault ("title", name);
}


void  XOSView::resize( void ){
  if ( grosview_ ) {
    int topmargin = MAX(vmargin_, 4);
    int leftmargin = MAX(hmargin_, 4);
    int headerH = gv_.showHeader ? (textHeight() + 7) : 0;
    int spacing = MAX(3, MIN(vspacing_, 6));
    int bevel = gv_.bevel ? 2 : 1;
    int outerPad = gv_.bevel ? 2 : 0;

    int availH = height_ - 2 * topmargin - headerH - (nummeters_ - 1) * spacing;
    int slotH = (nummeters_ > 0) ? (availH / nummeters_) : availH;
    if (slotH < 12) slotH = 12;

    int titleRowH = legend_ ? (textHeight() + 2) : 0;
    bool wantAxisText = ( gv_.bevel || gv_.forceGraph );
    int fullScaleH = 3 + smallTextHeight() + 1;
    int compactScaleH = 3;

    int scaleRowH = 0;
    bool drawTicks = false;
    bool drawAxisLabels = false;
    if ( gv_.showScale ) {
      if ( wantAxisText && slotH - titleRowH - 2 * bevel - fullScaleH >= 8 ) {
        scaleRowH = fullScaleH;
        drawTicks = true;
        drawAxisLabels = true;
      } else if ( slotH - titleRowH - 2 * bevel - compactScaleH >= 6 ) {
        scaleRowH = compactScaleH;
        drawTicks = true;
        drawAxisLabels = false;
      }
    }

    int barH = slotH - titleRowH - scaleRowH - 2 * bevel;
    if ( barH < 4 ) {
      titleRowH = (slotH >= 14 && legend_) ? (smallTextHeight() + 1) : 0;
      scaleRowH = 0;
      drawTicks = false;
      drawAxisLabels = false;
      barH = MAX(3, slotH - titleRowH - 2 * bevel);
    }

    gv_.headerH = headerH;
    gv_.bevelSize = bevel;
    gv_.titleRowH = titleRowH;
    gv_.scaleRowH = scaleRowH;
    gv_.slotSpacing = spacing;
    gv_.boxColW = gv_.numericBoxes ? MAX(44, smallTextWidth("999.9M") + 8) : 0;
    gv_.drawTicks = drawTicks;
    gv_.drawAxisLabels = drawAxisLabels;

    int barX = leftmargin + outerPad + bevel;
    int fullBarW = width_ - 2 * (leftmargin + outerPad + bevel);
    if ( fullBarW < 10 ) fullBarW = 10;

    int idx = 0;
    MeterNode *tmp = meters_;
    while ( tmp != NULL ) {
      int slotY = topmargin + headerH + idx * (slotH + spacing);
      int barY = slotY + titleRowH + bevel;
      int rightReserve = ( tmp->meter_->wantsGrosviewBoxes() && gv_.boxColW > 0 && fullBarW > gv_.boxColW + 40 )
        ? ( gv_.boxColW + 6 )
        : 0;
      int barW = fullBarW - rightReserve;
      if ( barW < 10 ) barW = 10;
      tmp->meter_->resize( barX, barY, barW, barH );
      tmp = tmp->next_;
      idx++;
    }
    return;
  }

  int spacing = vspacing_+1;
  int topmargin = vmargin_;
  int rightmargin = hmargin_;
  int newwidth = width_ - xoff_ - rightmargin;

  int newheight =
        (height_ -
         (topmargin + topmargin + (nummeters_-1)*spacing + nummeters_*yoff_)
        ) / nummeters_;
  newheight = (newheight >= 2) ? newheight : 2;


  int counter = 1;
  MeterNode *tmp = meters_;
  while ( tmp != NULL ) {
    tmp->meter_->resize( xoff_,
                         topmargin + counter*yoff_ + (counter-1)*(newheight+spacing),
                        newwidth, newheight );
    tmp = tmp->next_;

    counter++;
  }
}


XOSView::~XOSView( void ){
  MeterNode *tmp = meters_;
  while ( tmp != NULL ){
    MeterNode *save = tmp->next_;
    delete tmp->meter_;
    delete tmp;
    tmp = save;
  }
}

void XOSView::drawGrosviewChrome(void) {
  // Subtle outer bevel frame around the canvas
  if ( gv_.bevel && width_ > 4 && height_ > 4 ) {
    drawBevel( 0, 0, width_, height_, 1, gv_.barHighlight, gv_.barShadow );
    drawBevel( 1, 1, width_ - 2, height_ - 2, 1, gv_.barFrame, gv_.barShadow );
  }

  int leftmargin = MAX(hmargin_, 4);
  int topmargin = MAX(vmargin_, 4);

  if ( gv_.showHeader && gv_.headerH > 0 ) {
    char host[128];
    if ( gethostname(host, sizeof(host) - 1) != 0 )
      snprintf(host, sizeof(host), "localhost");
    host[sizeof(host) - 1] = '\0';

    int baseline = topmargin + textAscent();
    useSmallFont( false );
    setForeground( gv_.header );
    drawString( leftmargin + 2, baseline, host );

    const char *tag = gv_.forceGraph ? "gr_osview [strip]" : "gr_osview";
    useSmallFont( true );
    int tagW = smallTextWidth( tag );
    setForeground( gv_.tick );
    if ( leftmargin + 2 + textWidth(host) + 8 < width_ - leftmargin - 2 - tagW ) {
      drawString( width_ - leftmargin - 2 - tagW, baseline, tag );
    }
    useSmallFont( false );

    // Etched 2px horizontal groove under header
    int ruleY = topmargin + gv_.headerH - 3;
    setForeground( gv_.barShadow );
    drawLine( leftmargin + 1, ruleY, width_ - leftmargin - 2, ruleY );
    setForeground( gv_.barHighlight );
    drawLine( leftmargin + 1, ruleY + 1, width_ - leftmargin - 2, ruleY + 1 );
  }

  // Subtle etched divider grooves between meter panels (only in beveled mode)
  if ( gv_.bevel && gv_.slotSpacing >= 3 && nummeters_ > 1 ) {
    MeterNode *tmp = meters_;
    while ( tmp != NULL && tmp->next_ != NULL ) {
      int panelBottom = tmp->meter_->getY() + tmp->meter_->getHeight()
                      + gv_.bevelSize + gv_.scaleRowH;
      int divY = panelBottom + gv_.slotSpacing / 2;
      setForeground( gv_.barShadow );
      drawLine( leftmargin + 2, divY, width_ - leftmargin - 3, divY );
      setForeground( gv_.grid );
      drawLine( leftmargin + 2, divY + 1, width_ - leftmargin - 3, divY + 1 );
      tmp = tmp->next_;
    }
  }
}

void XOSView::draw(void) {
  if (windowVisibility != OBSCURED) {
    MeterNode *tmp = meters_;

    XOSDEBUG("Doing draw.\n");
    clear();

    if ( grosview_ )
      drawGrosviewChrome();

    while (tmp != NULL) {
      tmp->meter_->draw();
      tmp = tmp->next_;
    }
  }
  else {
    XOSDEBUG("Skipping draw:  not visible.\n");
  }
}

void XOSView::run( void ){
  while(!done_) {
    // Check for X11 events
    checkevent();

    // Check if the window has been resized (at least once)
    if (_deferred_resize) {
      resize();
      _deferred_resize = false;
      _deferred_redraw = true;
    }

    // redraw everything if needed
    if (_deferred_redraw) {
      draw();
      _deferred_redraw = false;
    }

    // Update the metrics & meters
    MeterNode *tmp = meters_;
    while ( tmp != NULL ){
      if ( tmp->meter_->requestevent() )
        tmp->meter_->checkevent();
      tmp = tmp->next_;
    }

    flush();

    /*  First, sleep for the proper integral number of seconds --
     *  usleep only deals with times less than 1 sec.  */
    if (sleeptime_) sleep((unsigned int)sleeptime_);
    if (usleeptime_) usleep( (unsigned int)usleeptime_);
  }
}

void XOSView::keyPressEvent( XKeyEvent &event ){
  char c = 0;
  KeySym key;

  XLookupString( &event, &c, 1, &key, NULL );

  if ( (c == 'q') || (c == 'Q') )
    done_ = 1;
}

void XOSView::checkArgs (int argc, char** argv) const
{
  //  The XWin constructor call in the XOSView constructor above
  //  modifies argc and argv, so by this
  //  point, all XResource arguments should be removed.  Since we currently
  //  don't have any other command-line arguments, perform a check here
  //  to make sure we don't get any more.
  if (argc == 1) return;  //  No arguments besides X resources.

  //  Skip to the first real argument.
  argc--;
  argv++;
  while (argc > 0 && argv && *argv)
  {
    switch (argv[0][1]) {
      case 'n': //  Check for -name option that was already parsed
		//  and acted upon by main().
		if (!strncasecmp(*argv, "-name", 6))
		{
		  argv++;	//  Skip arg to -name.
		  argc--;
		}
		break;
#if ( defined(XOSVIEW_NETBSD) || defined(XOSVIEW_FREEBSD) || \
      defined(XOSVIEW_OPENBSD) || defined(XOSVIEW_DFBSD) )
      case 'N': if (strlen(argv[0]) > 2)
      		  SetKernelName(argv[0]+2);
		else
		{
		  SetKernelName(argv[1]);
		  argc--;
		  argv++;
		}
		break;
#endif
	      /*  Fall through to default/error case.  */
      default:
      		std::cerr << "Ignoring unknown option '" << argv[0] << "'.\n";
	  	break;
    }
    argc--;
    argv++;
  }
}

void XOSView::exposeEvent(XExposeEvent &event) {
  _deferred_redraw = true;
  XOSDEBUG("Got expose event.\n");
}

/*
 * All window changes come in via XConfigureEvent (not
 * XResizeRequestEvent)
 */

void XOSView::resizeEvent( XConfigureEvent &event ) {
  XOSDEBUG("Got configure event.\n");

  if (event.width == width_ && event.height == height_)
    return;

  XOSDEBUG("Window has resized\n");

  width(event.width);
  height(event.height);

  _deferred_resize = true;
}

void XOSView::visibilityEvent(XVisibilityEvent &event) {
  if (event.state == VisibilityPartiallyObscured) {
    if (windowVisibility != FULLY_VISIBLE)
      _deferred_redraw = true;
    windowVisibility = PARTIALLY_VISIBILE;
  }
  else if (event.state == VisibilityFullyObscured) {
    windowVisibility = OBSCURED;
    _deferred_redraw = false;
  }
  else {
    if (windowVisibility != FULLY_VISIBLE)
      _deferred_redraw = true;
    windowVisibility = FULLY_VISIBLE;
  }

  XOSDEBUG("Got visibility event: %s\n",
    (windowVisibility == FULLY_VISIBLE)
        ? "Full"
        : (windowVisibility == PARTIALLY_VISIBILE)
            ? "Partial"
            : "Obscured"
    );
}

void XOSView::unmapEvent( XUnmapEvent & ev ){
  /* unclutter creates a subwindow of our window if it hides the cursor,
     we get the unmap event if the cursor is moved again. Don't treat it
     as main window unmap */
  if(ev.window == window_)
    windowVisibility = OBSCURED;
}
