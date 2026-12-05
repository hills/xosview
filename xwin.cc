#include "xwin.h"
#include "Xrm.h"
#include <X11/Xatom.h>
#include <X11/xpm.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <iostream>

//-----------------------------------------------------------------------------

//  argc is a reference, so that the changes to argc by XrmParseCommand are
//  noticed by the caller (XOSView, in this case).  BCG
XWin::XWin() {
}
//-----------------------------------------------------------------------------

XWin::XWin( int argc, char *argv[], int x, int y, int width, int height ) {

  std::cerr << "This constructor call is not supported! (" << __FILE__
       << ":" << __LINE__ << ")" << std::endl;
  exit (-1);
  //  FIXME BCG  This constructor needs to do much of the work of the above
  //  one.  Or, we need to drop this as a constructor.  As it is, it is
  //  VERY MUCH out of date.
  x_ = x;
  y_ = y;
  width_ = width;
  height_ = height;
  (void) argc;
  (void) argv;
}
//-----------------------------------------------------------------------------

void XWin::XWinInit (int argc, char** argv, char* geometry, Xrm* xrm) {
  (void) argc;
  (void) argv;  //  Avoid gcc warnings about unused variables.
  //  Eventually, we may want to have XWin handle some arguments other
  //  than resources, so argc and argv are left as parameters.  BCG

  geometry_ = geometry;  //  Save for later use.
  width_ = height_ = x_ = y_ = 0;
  xrmptr_ = xrm;

  name_ = (char *)malloc(0);
  font_ = NULL;
  smallFont_ = NULL;
  ownsSmallFont_ = false;
  target_ = None;
  buffer_ = None;
  buf_w_ = buf_h_ = 0;
  currentFg_ = 0;
  useSmallFont_ = false;
#ifdef USE_XFT
  xftDraw_ = NULL;
  xftFont_ = NULL;
  xftSmallFont_ = NULL;
  ownsXftSmallFont_ = false;
  xftColorCacheNext_ = 0;
  for ( int i = 0; i < XFT_COLOR_CACHE_SIZE; i++ )
    xftColorCache_[i].valid = false;
#endif
  done_ = 0;

  // Set up the default Events
  events_ = NULL;
  addEvent( new Event( this, ClientMessage, &XWin::deleteEvent ) );
  addEvent( new Event( this, MappingNotify, &XWin::mappingNotify ) );

  //openDisplay();  //  Done explicitly in xosview.cc.
}

XWin::~XWin( void ){

  // delete the events
  Event *event = events_;
  while ( event != NULL ){
    Event *save = event->next_;
    delete event;
    event = save;
  }

  XFree( title_.value );
  XFree( iconname_.value );
  XFree( sizehints_ );
  XFree( wmhints_ );
  XFree( classhints_ );
  XFreeGC( display_, gc_ );
#ifdef USE_XFT
  for ( int i = 0; i < XFT_COLOR_CACHE_SIZE; i++ ) {
    if ( xftColorCache_[i].valid )
      XftColorFree( display_, DefaultVisual( display_, screen() ), colormap_, &xftColorCache_[i].color );
  }
  if ( xftDraw_ != NULL )
    XftDrawDestroy( xftDraw_ );
  if ( ownsXftSmallFont_ && xftSmallFont_ != NULL )
    XftFontClose( display_, xftSmallFont_ );
  if ( xftFont_ != NULL )
    XftFontClose( display_, xftFont_ );
#endif
  if ( buffer_ != None )
    XFreePixmap( display_, buffer_ );
  if ( ownsSmallFont_ && smallFont_ != NULL )
    XFreeFont( display_, smallFont_ );
  if ( font_ != NULL )
    XFreeFont( display_, font_ );
  XDestroyWindow( display_, window_ );
  // close the connection to the display
  XCloseDisplay( display_ );
}
//-----------------------------------------------------------------------------

void XWin::init( int argc, char **argv ){
  XGCValues            gcv;
  XSetWindowAttributes xswa;
  Pixmap background_pixmap;

  setFont();
  setColors();
  getGeometry();

  borderwidth_ = atoi(getResourceOrUseDefault("borderwidth", "1"));

  window_ = XCreateSimpleWindow(display_, DefaultRootWindow(display_),
				sizehints_->x, sizehints_->y,
				sizehints_->width, sizehints_->height,
				borderwidth_,
				fgcolor_, bgcolor_);
  target_ = window_;
  currentFg_ = fgcolor_;
#ifdef USE_XFT
  xftDraw_ = XftDrawCreate(display_, window_,
                           DefaultVisual(display_, screen()), colormap_);
#endif


  setHints( argc, argv );

  // Finally, create a graphics context for the main window
  gcv.font = font_->fid;
  gcv.foreground = fgcolor_;
  gcv.background = bgcolor_;
  gc_ = XCreateGC(display_, window_,
		  (GCFont | GCForeground | GCBackground), &gcv);

  // Set main window's attributes (colormap, bit_gravity)
  xswa.colormap = colormap_;
  xswa.bit_gravity = NorthWestGravity;
  XChangeWindowAttributes(display_, window_,
			  (CWColormap | CWBitGravity), &xswa);

  // If there is a pixmap file, set it as the background
  if (getPixmap(&background_pixmap))
    XSetWindowBackgroundPixmap(display_,window_,background_pixmap);

  // add the events
  Event *tmp = events_;
  while ( tmp != NULL ){
    selectEvents( tmp->mask_ );
    tmp = tmp->next_;
  }

  // Map the main window
  map();
  flush();
  if(XGetWindowAttributes(display_, window_, &attr_) == 0){
    std::cerr <<"Error getting attributes of Main." <<std::endl;
    exit(2);
  }

  //  Create stipple pixmaps.
  stipples_[0] = createPixmap("\000\000", 2, 2);
  stipples_[1] = createPixmap("\002\000\001\000", 2, 4);
  stipples_[2] = createPixmap("\002\001", 2, 2);
  stipples_[3] = createPixmap("\002\003\001\003", 2, 4);
  doStippling_ = isResourceTrue("enableStipple");
}
//-----------------------------------------------------------------------------

void XWin::setFont( void ){
  // Set up the font
  if ( font_ != NULL )
    return;
  const char* fontName = getResource("font");

#ifdef USE_XFT
  if ( xftFont_ == NULL && fontName && !strncasecmp( fontName, "xft:", 4 ) ) {
    const char *pat = fontName + 4;
    xftFont_ = XftFontOpenName( display_, screen(), pat );
    if ( xftFont_ == NULL )
      xftFont_ = XftFontOpenName( display_, screen(), "Times:bold:italic:pixelsize=13" );
    if ( xftFont_ == NULL )
      xftFont_ = XftFontOpenName( display_, screen(), "serif:bold:italic:pixelsize=13" );
  }
#endif

  const char *fallbacks[] = {
    (fontName && strncasecmp(fontName, "xft:", 4) != 0) ? fontName : "",
    "-adobe-times-bold-i-normal--12-*",
    "-adobe-helvetica-bold-o-normal--12-*",
    "-adobe-helvetica-bold-o-normal--10-*",
    "7x13bold",
    "fixed",
    NULL
  };
  for ( int i = 0; fallbacks[i] != NULL; i++ ) {
    if ( fallbacks[i][0] == '\0' )
      continue;
    if ( (font_ = XLoadQueryFont(display_, fallbacks[i])) != NULL )
      return;
  }

  std::cerr <<name_ <<": font \"" << fontName
            << "\" does not exist; see xlsfonts(1)"
            << std::endl;
  exit(1);
}
//-----------------------------------------------------------------------------

void XWin::setHints( int argc, char *argv[] ){
  // Set up class hint
  if((classhints_ = XAllocClassHint()) == NULL){
    std::cerr <<"Error allocating class hint!" <<std::endl;
    exit(1);
  }
  //  We have to cast away the const's.
  classhints_->res_name = (char*) xrmptr_->instanceName();
  classhints_->res_class = (char*) xrmptr_->className();

  // Set up the window manager hints
  if((wmhints_ = XAllocWMHints()) == NULL){
    std::cerr <<"Error allocating Window Manager hints!" <<std::endl;
    exit(1);
  }
  wmhints_->flags = (InputHint|StateHint);
  wmhints_->input = True;
  wmhints_->initial_state = NormalState;

  // Set up XTextProperty for window name and icon name
  if(XStringListToTextProperty(&name_, 1, &title_) == 0){
    std::cerr <<"Error creating XTextProperty!" <<std::endl;
    exit(1);
  }
  if(XStringListToTextProperty(&name_, 1, &iconname_) == 0){
    std::cerr <<"Error creating XTextProperty!" <<std::endl;
    exit(1);
  }

  XSetWMProperties(display_, window_, &title_, &iconname_, argv, argc,
		   sizehints_, wmhints_, classhints_);

  // Set up the Atoms for delete messages
  wm_ = XInternAtom( display(), "WM_PROTOCOLS", False );
  wmdelete_ = XInternAtom( display(), "WM_DELETE_WINDOW", False );
  XChangeProperty( display(), window(), wm_, XA_ATOM, 32,
		   PropModeReplace, (unsigned char *)(&wmdelete_), 1 );
}
//-----------------------------------------------------------------------------

void XWin::openDisplay( void ){
  // Open connection to display selected by user
  if ((display_ = XOpenDisplay (display_name_)) == NULL) {
    std::cerr <<"Can't open display named " << display_name_ <<std::endl;
    exit(1);
  }

  colormap_ = DefaultColormap( display_, screen() );
}
//-----------------------------------------------------------------------------

void XWin::setColors( void ){
  XColor               color;
  const char *bgRes = getResource("background");
  const char *fgRes = getResource("foreground");

  // Main window's background color
  if (XParseColor(display_, colormap_, bgRes,
		  &color) == 0 ||
      XAllocColor(display_, colormap_, &color) == 0)
    bgcolor_ = WhitePixel(display_, DefaultScreen(display_));
  else
    bgcolor_ = color.pixel;

  // Main window's foreground color */
  if (XParseColor(display_, colormap_, fgRes,
		  &color) == 0 ||
      XAllocColor(display_, colormap_, &color) == 0)
    fgcolor_ = BlackPixel(display_, DefaultScreen(display_));
  else
    fgcolor_ = color.pixel;
}
//-----------------------------------------------------------------------------

int XWin::getPixmap(Pixmap *pixmap)
{
  char	*pixmap_file;
  XWindowAttributes	root_att;
  XpmAttributes		pixmap_att;

  pixmap_file = (char*) getResourceOrUseDefault("pixmapName",NULL);

  if (!pixmap_file)
    return 0;

  XGetWindowAttributes(display_, DefaultRootWindow(display_),&root_att);
  pixmap_att.closeness=30000;
  pixmap_att.colormap=root_att.colormap;
  pixmap_att.valuemask=XpmSize|XpmReturnPixels|XpmColormap|XpmCloseness;

  if (XpmReadFileToPixmap(display_,DefaultRootWindow(display_),pixmap_file,
      pixmap, NULL, &pixmap_att))
  {
    std::cerr << "Pixmap " << pixmap_file  << " not found" << std::endl;
    std::cerr << "Defaulting to blank" << std::endl;
    pixmap = NULL;
    return 0;
  }

  return 1;
}

//-----------------------------------------------------------------------------
void XWin::getGeometry( void ){
  char                 default_geometry[80];
  int                  bitmask;

  // Fill out a XsizeHints structure to inform the window manager
  // of desired size and location of main window.
  if((sizehints_ = XAllocSizeHints()) == NULL){
    std::cerr <<"Error allocating size hints!" <<std::endl;
    exit(1);
  }
  sizehints_->flags = PSize;
  sizehints_->height = height_;
  sizehints_->min_height = sizehints_->height;
  sizehints_->width = width_;
  sizehints_->min_width = sizehints_->width;
  sizehints_->x = x_;
  sizehints_->y = y_;

  // Construct a default geometry string
  snprintf(default_geometry, 80, "%dx%d+%d+%d", sizehints_->width,
	  sizehints_->height, sizehints_->x, sizehints_->y);

  // Process the geometry specification
  bitmask =  XGeometry(display_, DefaultScreen(display_),
		       getResourceOrUseDefault("geometry", geometry_),
                       default_geometry,
		       0,
		       1, 1, 0, 0, &(sizehints_->x), &(sizehints_->y),
		       &(sizehints_->width), &(sizehints_->height));

  // Check bitmask and set flags in XSizeHints structure
  if (bitmask & (WidthValue | HeightValue)){
    sizehints_->flags |= PPosition;
    width_ = sizehints_->width;
    height_ = sizehints_->height;
  }

  if (bitmask & (XValue | YValue)){
    sizehints_->flags |= USPosition;
    x_ = sizehints_->x;
    y_ = sizehints_->y;
  }
}
//-----------------------------------------------------------------------------

void XWin::selectEvents( long mask ){
  XWindowAttributes    xAttr;
  XSetWindowAttributes xSwAttr;

  if ( XGetWindowAttributes( display_, window_, &xAttr ) != 0 ){
    xSwAttr.event_mask = xAttr.your_event_mask | mask;
    XChangeWindowAttributes( display_, window_, CWEventMask, &xSwAttr );
  }
}

void XWin::ignoreEvents( long mask ){
  XWindowAttributes    xAttr;
  XSetWindowAttributes xSwAttr;

  if ( XGetWindowAttributes( display_, window_, &xAttr ) != 0 ){
    xSwAttr.event_mask = xAttr.your_event_mask & mask;
    XChangeWindowAttributes( display_, window_, CWEventMask, &xSwAttr );
  }
}
//-----------------------------------------------------------------------------

void XWin::checkevent( void ){
  XEvent event;

  while ( XEventsQueued( display_, QueuedAfterReading ) ){
    XNextEvent( display_, &event );

    // call all of the Event's call back functions to process this event
    Event *tmp = events_;
    while ( tmp != NULL ){
      tmp->callBack( event );
      tmp = tmp->next_;
    }
  }
}
//-----------------------------------------------------------------------------

void XWin::addEvent( Event *event ){
  Event *tmp = events_;

  if ( events_ == NULL )
    events_ = event;
  else {
    while ( tmp->next_ != NULL )
      tmp = tmp->next_;
    tmp->next_ = event;
  }
}
//-----------------------------------------------------------------------------

const char *XWin::getResourceOrUseDefault( const char *name, const char* defaultVal ){

  const char* retval = xrmptr_->getResource (name);
  if (retval)
    return retval;
  else
    return defaultVal;
}

//-----------------------------------------------------------------------------

const char *XWin::getResource( const char *name ){
  const char* retval = xrmptr_->getResource (name);
  if (retval)
    return retval;
  else
  {
    std::cerr << "Error:  Couldn't find '" << name << "' resource in the resource database!\n";
    exit (-1);
      /*  Some compilers aren't smart enough to know that exit() exits.  */
    return NULL;
  }
}

//-----------------------------------------------------------------------------

void XWin::dumpResources( std::ostream &os ){
std::cerr << "Function not implemented!\n";  //  BCG  FIXME  Need to make this.
(void) os;  //  Keep gcc happy.
}
//-----------------------------------------------------------------------------

unsigned long XWin::allocColor( const char *name ){
  XColor exact, closest;

  if ( XAllocNamedColor( display_, colormap(), name, &closest, &exact ) == 0 ) {
    if ( XParseColor( display_, colormap(), name, &exact ) == 0 ||
         XAllocColor( display_, colormap(), &exact ) == 0 ) {
      std::cerr <<"XWin::allocColor() : failed to alloc : " <<name <<std::endl;
      return BlackPixel( display_, screen() );
    }
    return exact.pixel;
  }

  return closest.pixel;
}
//-----------------------------------------------------------------------------

void XWin::setSmallFont( const char *preferred ){
#ifdef USE_XFT
  if ( xftSmallFont_ == NULL && preferred && !strncasecmp( preferred, "xft:", 4 ) ) {
    const char *pat = preferred + 4;
    xftSmallFont_ = XftFontOpenName( display_, screen(), pat );
    if ( xftSmallFont_ == NULL )
      xftSmallFont_ = XftFontOpenName( display_, screen(), "Times:bold:italic:pixelsize=11" );
    if ( xftSmallFont_ == NULL )
      xftSmallFont_ = XftFontOpenName( display_, screen(), "serif:bold:italic:pixelsize=11" );
    if ( xftSmallFont_ != NULL ) {
      ownsXftSmallFont_ = true;
    } else if ( xftFont_ != NULL ) {
      xftSmallFont_ = xftFont_;
      ownsXftSmallFont_ = false;
    }
  } else if ( xftSmallFont_ == NULL && xftFont_ != NULL ) {
    xftSmallFont_ = xftFont_;
    ownsXftSmallFont_ = false;
  }
#endif

  if ( smallFont_ != NULL )
    return;

  const char *candidates[] = {
    (preferred && strncasecmp(preferred, "xft:", 4) != 0) ? preferred : "",
    "-adobe-times-bold-i-normal--10-*-75-75-*",
    "-adobe-times-bold-i-normal--10-*",
    "-adobe-helvetica-bold-o-normal--10-*",
    "6x10",
    "5x7",
    "6x9",
    "5x8",
    "fixed",
    NULL
  };

  for ( int i = 0; candidates[i] != NULL; i++ ) {
    if ( candidates[i][0] == '\0' )
      continue;
    XFontStruct *f = XLoadQueryFont( display_, candidates[i] );
    if ( f != NULL ) {
      smallFont_ = f;
      ownsSmallFont_ = true;
      return;
    }
  }

  smallFont_ = font_;
  ownsSmallFont_ = false;
}

void XWin::useSmallFont( bool useSmall ){
  useSmallFont_ = useSmall;
  XFontStruct *f = ( useSmall && smallFont_ != NULL ) ? smallFont_ : font_;
  if ( f != NULL )
    XSetFont( display_, gc_, f->fid );
}

#ifdef USE_XFT
XftColor *XWin::getXftColor( unsigned long pixel ){
  for ( int i = 0; i < XFT_COLOR_CACHE_SIZE; i++ ) {
    if ( xftColorCache_[i].valid && xftColorCache_[i].pixel == pixel )
      return &xftColorCache_[i].color;
  }

  XColor xc;
  xc.pixel = pixel;
  XQueryColor( display_, colormap_, &xc );

  XRenderColor rc;
  rc.red   = xc.red;
  rc.green = xc.green;
  rc.blue  = xc.blue;
  rc.alpha = 0xffff;

  int slot = xftColorCacheNext_;
  xftColorCacheNext_ = ( xftColorCacheNext_ + 1 ) % XFT_COLOR_CACHE_SIZE;
  if ( xftColorCache_[slot].valid ) {
    XftColorFree( display_, DefaultVisual( display_, screen() ), colormap_, &xftColorCache_[slot].color );
    xftColorCache_[slot].valid = false;
  }
  if ( XftColorAllocValue( display_, DefaultVisual( display_, screen() ), colormap_,
                           &rc, &xftColorCache_[slot].color ) ) {
    xftColorCache_[slot].pixel = pixel;
    xftColorCache_[slot].valid = true;
    return &xftColorCache_[slot].color;
  }
  return NULL;
}
#endif

void XWin::drawString( int x, int y, const char *str ){
  if ( !str || !*str )
    return;
#ifdef USE_XFT
  XftFont *xf = ( useSmallFont_ && xftSmallFont_ != NULL ) ? xftSmallFont_ : xftFont_;
  if ( xftDraw_ != NULL && xf != NULL ) {
    XftColor *col = getXftColor( currentFg_ );
    if ( col != NULL ) {
      XftDrawStringUtf8( xftDraw_, col, xf, x, y,
                         (const FcChar8 *)str, strlen( str ) );
      return;
    }
  }
#endif
  XDrawString( display_, window_, gc_, x, y, str, strlen( str ) );
}

int XWin::textWidth( const char *str, int n ){
  if ( !str || n <= 0 )
    return 0;
#ifdef USE_XFT
  if ( xftFont_ != NULL ) {
    XGlyphInfo ext;
    XftTextExtentsUtf8( display_, xftFont_, (const FcChar8 *)str, n, &ext );
    int rightEdge = ext.width - ext.x;
    return ( rightEdge > ext.xOff ) ? rightEdge : ext.xOff;
  }
#endif
  return XTextWidth( font_, str, n );
}

int XWin::textAscent( void ){
#ifdef USE_XFT
  if ( xftFont_ != NULL )
    return xftFont_->ascent;
#endif
  return font_->ascent;
}

int XWin::textDescent( void ){
#ifdef USE_XFT
  if ( xftFont_ != NULL )
    return xftFont_->descent;
#endif
  return font_->descent;
}

int XWin::smallTextWidth( const char *str, int n ){
  if ( !str || n <= 0 )
    return 0;
#ifdef USE_XFT
  XftFont *xf = xftSmallFont_ ? xftSmallFont_ : xftFont_;
  if ( xf != NULL ) {
    XGlyphInfo ext;
    XftTextExtentsUtf8( display_, xf, (const FcChar8 *)str, n, &ext );
    int rightEdge = ext.width - ext.x;
    return ( rightEdge > ext.xOff ) ? rightEdge : ext.xOff;
  }
#endif
  XFontStruct *f = smallFont_ ? smallFont_ : font_;
  return XTextWidth( f, str, n );
}

int XWin::smallTextAscent( void ){
#ifdef USE_XFT
  XftFont *xf = xftSmallFont_ ? xftSmallFont_ : xftFont_;
  if ( xf != NULL )
    return xf->ascent;
#endif
  return (smallFont_ ? smallFont_ : font_)->ascent;
}

int XWin::smallTextDescent( void ){
#ifdef USE_XFT
  XftFont *xf = xftSmallFont_ ? xftSmallFont_ : xftFont_;
  if ( xf != NULL )
    return xf->descent;
#endif
  return (smallFont_ ? smallFont_ : font_)->descent;
}

void XWin::setLineDashed( bool dashed ){
  XGCValues xgcv;
  if ( dashed ) {
    static const char dashList[2] = { 2, 2 };
    XSetDashes( display_, gc_, 0, dashList, 2 );
    xgcv.line_style = LineOnOffDash;
  } else {
    xgcv.line_style = LineSolid;
  }
  XChangeGC( display_, gc_, GCLineStyle, &xgcv );
}

void XWin::drawBevel( int x, int y, int w, int h, int thickness,
                      unsigned long topLeft, unsigned long bottomRight ){
  if ( w <= 0 || h <= 0 || thickness <= 0 )
    return;
  for ( int i = 0; i < thickness; i++ ) {
    int x0 = x + i;
    int y0 = y + i;
    int x1 = x + w - 1 - i;
    int y1 = y + h - 1 - i;
    if ( x1 < x0 || y1 < y0 )
      break;
    setForeground( topLeft );
    XDrawLine( display_, target_, gc_, x0, y0, x1, y0 );
    XDrawLine( display_, target_, gc_, x0, y0, x0, y1 );
    setForeground( bottomRight );
    XDrawLine( display_, target_, gc_, x0, y1, x1, y1 );
    XDrawLine( display_, target_, gc_, x1, y0, x1, y1 );
  }
}

bool XWin::beginBuffer( int w, int h ){
  if ( w <= 0 || h <= 0 || window_ == None )
    return false;
  if ( buffer_ == None || w > buf_w_ || h > buf_h_ ) {
    if ( buffer_ != None )
      XFreePixmap( display_, buffer_ );
    int nw = ( w > buf_w_ ) ? w : buf_w_;
    int nh = ( h > buf_h_ ) ? h : buf_h_;
    if ( nw < 64 ) nw = 64;
    if ( nh < 32 ) nh = 32;
    buffer_ = XCreatePixmap( display_, window_, nw, nh, attr_.depth );
    if ( buffer_ == None ) {
      buf_w_ = buf_h_ = 0;
      target_ = window_;
      return false;
    }
    buf_w_ = nw;
    buf_h_ = nh;
  }
  target_ = buffer_;
  return true;
}

void XWin::endBuffer( int dst_x, int dst_y, int w, int h ){
  if ( target_ == buffer_ && buffer_ != None && w > 0 && h > 0 ) {
    XCopyArea( display_, buffer_, window_, gc_, 0, 0, w, h, dst_x, dst_y );
  }
  target_ = window_;
}
//-----------------------------------------------------------------------------

void XWin::deleteEvent( XEvent &event ){
  if ( (event.xclient.message_type == wm_ ) &&
       ((unsigned)event.xclient.data.l[0] == wmdelete_) )
    done( 1 );
}
//-----------------------------------------------------------------------------

XWin::Event::Event( XWin *parent, int event, EventCallBack callBack ){
  next_ = NULL;
  parent_ = parent;
  event_ = event;
  callBack_ = callBack;

  switch ( event_ ){
  case ButtonPress:
    mask_ = ButtonPressMask;
    break;
  case ButtonRelease:
    mask_ = ButtonReleaseMask;
    break;
  case EnterNotify:
    mask_ = EnterWindowMask;
    break;
  case LeaveNotify:
    mask_ = LeaveWindowMask;
    break;
  case MotionNotify:
    mask_ = PointerMotionMask;
    break;
  case FocusIn:
  case FocusOut:
    mask_ = FocusChangeMask;
    break;
  case KeymapNotify:
    mask_ = KeymapStateMask;
    break;
  case KeyPress:
    mask_ = KeyPressMask;
    break;
  case KeyRelease:
    mask_ = KeyReleaseMask;
    break;
  case MapNotify:
  case SelectionClear:
  case SelectionNotify:
  case SelectionRequest:
  case ClientMessage:
  case MappingNotify:
    mask_ = NoEventMask;
    break;
  case Expose:
  case GraphicsExpose:
  case NoExpose:
    mask_ = ExposureMask;
    break;
  case ColormapNotify:
    mask_ = ColormapChangeMask;
    break;
  case PropertyNotify:
    mask_ = PropertyChangeMask;
    break;
  case UnmapNotify:
  case ReparentNotify:
  case GravityNotify:
  case DestroyNotify:
  case CirculateNotify:
  case ConfigureNotify:
    mask_ = StructureNotifyMask | SubstructureNotifyMask;
    break;
  case CreateNotify:
    mask_ = SubstructureNotifyMask;
    break;
  case VisibilityNotify:
    mask_ = VisibilityChangeMask;
    break;
  // The following are used by window managers
  case CirculateRequest:
  case ConfigureRequest:
  case MapRequest:
    mask_ = SubstructureRedirectMask;
    break;
  case ResizeRequest:
    mask_ = ResizeRedirectMask;
    break;
  default:
    std::cerr <<"XWin::Event::Event() : unknown event type : " <<event_ <<std::endl;
    mask_ = NoEventMask;
    break;
  }
}
