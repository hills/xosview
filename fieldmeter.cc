//
//  Copyright (c) 1994, 1995, 2006 by Mike Romberg ( mike.romberg@noaa.gov )
//
//  This file may be distributed under terms of the GPL
//

#include "fieldmeter.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <iostream>


FieldMeter::FieldMeter( XOSView *parent, int numfields, const char *title,
                        const char *legend, int docaptions, int dolegends,
                        int dousedlegends )
: Meter(parent, title, legend, docaptions, dolegends, dousedlegends){
    /*  We need to set print_ to something valid -- the meters
     *  apparently get drawn before the meters have a chance to call
     *  CheckResources() themselves.  */
  numWarnings_ = printedZeroTotalMesg_ = 0;
  print_ = PERCENT;
  metric_ = false;
  usedoffset_ = 0;
  used_ = 0;
  lastused_ = -1;
  peakFrac_ = 0.0;
  peakVal_ = 0.0;
  peakHoldCounter_ = 0;
  lastPeakPx_ = -1;
  limitFrac_ = 0.0;
  lastScaleTotal_ = -1.0;
  lastBoxTotal_ = -1.0;
  lastBoxPeak_ = -1.0;
  lastBoxUsed_ = -1.0;
  fields_ = NULL;
  colors_ = NULL;
  lastvals_ = NULL;
  lastx_ = NULL;
  setNumFields(numfields);
}

void
FieldMeter::disableMeter ( )
{
  setNumFields(1);
  setfieldcolor (0, "gray");
  Meter::legend ("Disabled");
  // And specify the total of 1.0, so the meter is grayed out.
  total_ = 1.0;
  fields_[0] = 1.0;
}


FieldMeter::~FieldMeter( void ){
  delete[] fields_;
  delete[] colors_;
  delete[] lastvals_;
  delete[] lastx_;
}

void FieldMeter::checkResources( void ){
  Meter::checkResources();
  usedcolor_ = parent_->allocColor( parent_->getResource( "usedLabelColor") );

  if ( parent_->isGrosview() ) {
    const GrosviewTheme &gv = parent_->gvTheme();
    limitFrac_ = gv.defaultLimit;

    if ( title_ && title_[0] != '\0' ) {
      char exactKey[64], baseKey[64];
      size_t i = 0;
      for ( ; title_[i] != '\0' && i < 48; i++ )
        exactKey[i] = (char)tolower((unsigned char)title_[i]);
      exactKey[i] = '\0';

      size_t baseLen = i;
      while ( baseLen > 0 && isdigit((unsigned char)exactKey[baseLen - 1]) )
        baseLen--;
      memcpy( baseKey, exactKey, baseLen );
      baseKey[baseLen] = '\0';

      snprintf( exactKey + i, sizeof(exactKey) - i, "Limit" );
      const char *limRes = parent_->getResourceOrUseDefault( exactKey, NULL );
      if ( !limRes && baseLen > 0 && baseLen != i ) {
        snprintf( baseKey + baseLen, sizeof(baseKey) - baseLen, "Limit" );
        limRes = parent_->getResourceOrUseDefault( baseKey, NULL );
      }
      if ( limRes ) {
        limitFrac_ = atof( limRes );
        if ( limitFrac_ < 0.0 ) limitFrac_ = 0.0;
        if ( limitFrac_ > 1.0 ) limitFrac_ = 1.0;
      }
    }
  }
}


void FieldMeter::SetUsedFormat ( const char * const fmt ) {
    /*  Do case-insensitive compares.  */
  if (!strncasecmp (fmt, "percent", 8))
    print_ = PERCENT;
  else if (!strncasecmp (fmt, "autoscale", 10))
    print_ = AUTOSCALE;
  else if (!strncasecmp (fmt, "float", 6))
    print_ = FLOAT;
  else {
    std::cerr << "Error:  could not parse format of '" << fmt << "'.\n"
              << "  I expected one of 'percent', 'autoscale', or 'float'"
              << " (Case-insensitive)." << std::endl;
    exit(1);
  }
}

void FieldMeter::setUsed (double val, double total)
{
  if (print_ == FLOAT)
    used_ = val;
  else if (print_ == PERCENT)
  {
    if (total != 0.0)
      used_ = val / total * 100.0;
    else
    {
      if (!printedZeroTotalMesg_) {
        printedZeroTotalMesg_ = 1;
        std::cerr << "Warning: " << name() << " meter had a zero total field! "
                  << "Would have caused a div-by-zero exception." << std::endl;
      }
      used_ = 0.0;
    }
  }
  else if (print_ == AUTOSCALE)
    used_ = val;
  else {
    std::cerr << "Error in " << name() << ":  I can't handle a UsedType enum "
              << "value of " << print_ << "!" << std::endl;
    exit(1);
  }
}

void FieldMeter::reset( void ){
  for ( int i = 0 ; i < numfields_ ; i++ )
    lastvals_[i] = lastx_[i] = -1;
  lastPeakPx_ = -1;
}

void FieldMeter::setfieldcolor( int field, const char *color ){
  colors_[field] = parent_->allocColor( color );
}

void FieldMeter::setfieldcolor( int field, unsigned long color ) {
  colors_[field] = color;
}

void FieldMeter::draw( void ){
  if ( parent_->isGrosview() ) {
    const GrosviewTheme &gv = parent_->gvTheme();
    int bevel = gv.bevelSize;
    if ( gv.bevel ) {
      parent_->drawBevel( x_ - 2, y_ - 2, width_ + 4, height_ + 4, 1,
                          gv.barShadow, gv.barHighlight );
      parent_->drawBevel( x_ - 1, y_ - 1, width_ + 2, height_ + 2, 1,
                          gv.barShadow, gv.barFrame );
    } else {
      parent_->setForeground( gv.barFrame );
      parent_->drawRectangle( x_ - 1, y_ - 1, width_ + 1, height_ + 1 );
    }
    (void)bevel;

    drawGrosviewHeader();
    drawGrosviewScale();
    drawGrosviewLimitNotches( computeActiveFrac() );
    if ( width_ > 0 && height_ > 0 ) {
      parent_->setForeground( gv.barBg );
      parent_->fillRect( x_, y_, width_, height_ );
    }
    drawfields( 1 );
    return;
  }

    /*  Draw the outline for the fieldmeter.  */
  parent_->setForeground( parent_->foreground() );
  parent_->drawRectangle( x_ - 1, y_ - 1, width_ + 2, height_ + 2 );
  if ( dolegends_ ){
    parent_->setForeground( textcolor_ );

    int offset;
    if ( dousedlegends_ )
      offset = parent_->textWidth( "XXXXXXXXXX" );
    else
      offset = parent_->textWidth( "XXXXXX" );

    parent_->drawString( x_ - offset + 1, y_ + height_, title_ );
  }

  drawlegend();
  drawfields( 1 );
}

void FieldMeter::drawlegend( void ){
  if ( parent_->isGrosview() ) {
    drawGrosviewHeader();
    return;
  }

  char *tmp1, *tmp2, buff[100];
  int n, x = x_;

  if (!docaptions_ || !dolegends_)
    return;

  parent_->clear( x_, y_ - 5 - parent_->textHeight(),
                  width_ + 5, parent_->textHeight() + 4 );

  tmp1 = tmp2 = legend_;
  for ( int i = 0 ; i < numfields_ ; i++ ){
    n = 0;
    while ( (*tmp2 != '/') && (*tmp2 != '\0') ){
      if ( (*tmp2 == '\\') && (*(tmp2 + 1) == '/') ) // allow '/' in field as '\/'
        memmove( tmp2, tmp2 + 1, strlen(tmp2) );
      tmp2++;
      n++;
    }
    tmp2++;
    strncpy( buff, tmp1, n );
    buff[n] = '\0';
    parent_->setStippleN(i%4);
    parent_->setForeground( colors_[i] );
    parent_->drawString( x, y_ - 5, buff );
    x += parent_->textWidth( buff, n );
    parent_->setForeground( parent_->foreground() );
    if ( i != numfields_ - 1 )
      parent_->drawString( x, y_ - 5, "/" );
    x += parent_->textWidth( "/", 1 );
    tmp1 = tmp2;
  }
  parent_->setStippleN(0);	/*  Restore default all-bits stipple.  */
}

void FieldMeter::drawused( int mandatory ){
  if ( !mandatory )
    if ( lastused_ == used_ )
      return;

  parent_->setStippleN(0);	/*  Use all-bits stipple.  */
  static const int onechar = parent_->textWidth( "X" );
  if (!usedoffset_)  // metric meters need extra space for '-' sign
    usedoffset_ = ( metric_ ? parent_->textWidth( "XXXXXX" )
                            : parent_->textWidth( "XXXXX" ) );
  char buf[10];

  if (print_ == PERCENT){
    snprintf( buf, 10, "%d%%", (int)used_ );
  }
  else if (print_ == AUTOSCALE){
    char scale[2];
    double scaled_used = scaleValue(used_, scale, metric_);
    /*  For now, we can only print 3 characters, plus the optional sign and
     *  suffix, without overprinting the legends.  Thus, we can
     *  print 965, or we can print 34, but we can't print 34.7 (the
     *  decimal point takes up one character).  bgrayson   */
    if (scaled_used == 0.0)
      snprintf (buf, 10, "0");
    else {
      if (scaled_used < 0 && !metric_)
        snprintf (buf, 10, "-");
      else if ( fabs(scaled_used) < 9.95 )
        //  9.95 or above would get
        //  rounded to 10.0, which is too wide.
        snprintf (buf, 10, "%.1f%s", scaled_used, scale);
      else
        snprintf (buf, 10, "%.0f%s", scaled_used, scale);
    }
  }
  else {
    if ( fabs(used_) < 99.95 )
      snprintf( buf, 10, "%.1f", used_ );
    else  // drop the decimal if the string gets too long
      snprintf( buf, 10, "%.0f", used_ );
  }

  parent_->clear( x_ - usedoffset_, y_ + height_ - parent_->textHeight(),
                  usedoffset_ - onechar / 2, parent_->textHeight() + 1 );
  parent_->setForeground( usedcolor_ );
  parent_->drawString( x_ - (strlen( buf ) + 1 ) * onechar + 2,
                       y_ + height_, buf );
  lastused_ = used_;
}

void FieldMeter::drawfields( int mandatory ){
  if ( parent_->isGrosview() ) {
    drawGrosviewBarFields( mandatory );
    return;
  }

  int twidth, x = x_;

  if ( total_ == 0 )
    return;

  for ( int i = 0 ; i < numfields_ ; i++ ){
    /*  Look for bogus values.  */
    if (fields_[i] < 0.0 && !metric_) {
      /*  Only print a warning 5 times per meter, followed by a
       *  message about no more warnings.  */
      numWarnings_ ++;
      if (numWarnings_ < 5)
        std::cerr << "Warning: meter " << name() << " had a negative value of "
                  << fields_[i] << " for field " << i << std::endl;
      if (numWarnings_ == 5)
        std::cerr << "Future warnings from the " << name() << " meter will not "
                  << "be displayed." << std::endl;
    }

    twidth = (int)fabs(((width_ * fields_[i]) / total_));
    if ( (i == numfields_ - 1) && ((x + twidth) != (x_ + width_)) )
      twidth = width_ + x_ - x;

    if ( mandatory || (twidth != lastvals_[i]) || (x != lastx_[i]) ){
      parent_->setForeground( colors_[i] );
      parent_->setStippleN(i%4);
      parent_->drawFilledRectangle( x, y_, twidth, height_ );
      parent_->setStippleN(0);	/*  Restore all-bits stipple.  */
      lastvals_[i] = twidth;
      lastx_[i] = x;
    }
    x += twidth;
  }
  if ( dousedlegends_ )
    drawused( mandatory );
}

void FieldMeter::checkevent( void ){
  drawfields(0);
}

void FieldMeter::setNumFields(int n){
  numfields_ = n;
  delete[] fields_;
  delete[] colors_;
  delete[] lastvals_;
  delete[] lastx_;
  fields_ = new double[numfields_];
  colors_ = new unsigned long[numfields_];
  lastvals_ = new int[numfields_];
  lastx_ = new int[numfields_];

  total_ = 0;
  for ( int i = 0 ; i < numfields_ ; i++ ){
    fields_[i] = 0.0;             /* egcs 2.91.66 bug !? don't do this and */
    lastvals_[i] = lastx_[i] = 0; /* that in a single statement or it'll   */
                                  /* overwrite too much with 0 ...         */
				  /* Thomas Waldmann ( tw@com-ma.de )      */
  }
}

bool FieldMeter::checkX(int x, int width) const {
  if ((x < x_) || (x + width < x_)
      || (x > x_ + width_) || (x + width > x_ + width_)){
    std::cerr << "FieldMeter::checkX() : bad horiz values for meter : "
         << name() << std::endl;

    std::cerr <<"value "<<x<<", width "<<width<<", total_ = "<<total_<<std::endl;

    for (int i = 0 ; i < numfields_ ; i++)
      std::cerr <<"fields_[" <<i <<"] = " <<fields_[i] <<",";
    std::cerr <<std::endl;

    return false;
  }

  return true;
}

bool FieldMeter::wantsGrosviewBoxes( void ) const {
  return parent_->isGrosview()
      && parent_->gvTheme().numericBoxes
      && dousedlegends_
      && ( print_ != PERCENT );
}

unsigned long FieldMeter::effectiveFieldColor( int field ) const {
  if ( parent_->isGrosview() && field == numfields_ - 1 ) {
    const GrosviewTheme &gv = parent_->gvTheme();
    if ( colors_[field] == gv.defaultAquamarine )
      return gv.idleColor;
  }
  return colors_[field];
}

double FieldMeter::computeActiveFrac( void ) const {
  if ( total_ <= 0.0 || numfields_ <= 0 )
    return 0.0;
  double sum = 0.0;
  int limit = ( numfields_ > 1 ) ? ( numfields_ - 1 ) : 1;
  for ( int i = 0; i < limit; i++ ) {
    if ( fields_[i] > 0.0 )
      sum += fields_[i];
  }
  double frac = sum / total_;
  if ( frac < 0.0 ) frac = 0.0;
  if ( frac > 1.0 ) frac = 1.0;
  return frac;
}

void FieldMeter::updatePeak( double activeFrac ) {
  const GrosviewTheme &gv = parent_->gvTheme();
  double curVal = ( total_ > 0.0 ) ? ( activeFrac * total_ ) : 0.0;
  if ( activeFrac >= peakFrac_ ) {
    peakFrac_ = activeFrac;
    peakHoldCounter_ = gv.peakHold;
  } else if ( peakHoldCounter_ > 0 ) {
    peakHoldCounter_--;
  } else {
    peakFrac_ *= gv.peakDecay;
    if ( peakFrac_ < activeFrac )
      peakFrac_ = activeFrac;
    if ( peakFrac_ < 0.002 )
      peakFrac_ = 0.0;
  }

  if ( curVal >= peakVal_ ) {
    peakVal_ = curVal;
  } else if ( peakHoldCounter_ <= 0 ) {
    peakVal_ *= gv.peakDecay;
    if ( peakVal_ < curVal )
      peakVal_ = curVal;
    if ( peakVal_ < 0.001 )
      peakVal_ = 0.0;
  }
}

void FieldMeter::formatScaleVal( double val, char *buf, size_t len ) const {
  if ( print_ == PERCENT ) {
    snprintf( buf, len, "%d%%", (int)(val + 0.5) );
  } else if ( print_ == AUTOSCALE ) {
    char scale[2];
    double scaled = scaleValue( val, scale, metric_ );
    if ( fabs(scaled) < 0.05 )
      snprintf( buf, len, "0" );
    else if ( fabs(scaled) < 9.95 )
      snprintf( buf, len, "%.1f%s", scaled, scale );
    else
      snprintf( buf, len, "%.0f%s", scaled, scale );
  } else {
    if ( fabs(val) < 0.05 )
      snprintf( buf, len, "0" );
    else if ( fabs(val) < 9.95 )
      snprintf( buf, len, "%.1f", val );
    else
      snprintf( buf, len, "%.0f", val );
  }
}

void FieldMeter::formatUsedStr( char *buf, size_t len ) const {
  if ( print_ == PERCENT ) {
    snprintf( buf, len, "%d%%", (int)(used_ + 0.5) );
  } else if ( print_ == AUTOSCALE ) {
    char scale[2];
    double scaled_used = scaleValue( used_, scale, metric_ );
    if ( scaled_used == 0.0 )
      snprintf( buf, len, "0" );
    else if ( scaled_used < 0 && !metric_ )
      snprintf( buf, len, "-" );
    else if ( fabs(scaled_used) < 9.95 )
      snprintf( buf, len, "%.1f%s", scaled_used, scale );
    else
      snprintf( buf, len, "%.0f%s", scaled_used, scale );
  } else {
    if ( fabs(used_) < 99.95 )
      snprintf( buf, len, "%.1f", used_ );
    else
      snprintf( buf, len, "%.0f", used_ );
  }
}

static void formatGrosviewTitle( const char *raw, char *out, size_t len ) {
  if ( !raw || raw[0] == '\0' ) {
    out[0] = '\0';
    return;
  }
  if ( !strcasecmp( raw, "CPU" ) ) {
    snprintf( out, len, "CPU Usage:" );
  } else if ( !strncasecmp( raw, "CPU", 3 ) && isdigit( (unsigned char)raw[3] ) ) {
    snprintf( out, len, "CPU %s Usage:", raw + 3 );
  } else if ( !strcasecmp( raw, "MEM" ) ) {
    snprintf( out, len, "Memory:" );
  } else if ( !strcasecmp( raw, "DISK" ) ) {
    snprintf( out, len, "Disk I/O:" );
  } else if ( !strcasecmp( raw, "SWAP" ) ) {
    snprintf( out, len, "Swap:" );
  } else if ( !strcasecmp( raw, "PAGE" ) ) {
    snprintf( out, len, "Paging:" );
  } else if ( !strcasecmp( raw, "NET" ) ) {
    snprintf( out, len, "Network:" );
  } else if ( !strcasecmp( raw, "LOAD" ) ) {
    snprintf( out, len, "Load:" );
  } else if ( !strcasecmp( raw, "BTRY" ) ) {
    snprintf( out, len, "Battery:" );
  } else if ( !strcasecmp( raw, "IRQs" ) || !strcasecmp( raw, "INTS" ) ) {
    snprintf( out, len, "Interrupts:" );
  } else if ( !strncasecmp( raw, "WLAN", 4 ) ) {
    snprintf( out, len, "Wireless:" );
  } else {
    snprintf( out, len, "%s:", raw );
  }
}

static const char *formatGrosviewField( const char *title, const char *lower ) {
  bool isCpu  = ( title && !strncasecmp( title, "CPU", 3 ) );
  bool isMem  = ( title && !strcasecmp( title, "MEM" ) );
  bool isPage = ( title && !strcasecmp( title, "PAGE" ) );
  bool isBtry = ( title && !strcasecmp( title, "BTRY" ) );

  if ( isCpu ) {
    if ( !strcmp( lower, "usr" ) ) return "user";
    if ( !strcmp( lower, "nic" ) ) return "nice";
    if ( !strcmp( lower, "wio" ) ) return "wait";
    if ( !strcmp( lower, "int" ) ) return "intr";
    if ( !strcmp( lower, "hi"  ) ) return "hintr";
    if ( !strcmp( lower, "si"  ) ) return "sintr";
    if ( !strcmp( lower, "gst" ) ) return "guest";
    if ( !strcmp( lower, "stl" ) ) return "steal";
  } else if ( isMem ) {
    if ( !strcmp( lower, "used"  ) ) return "user";
    if ( !strcmp( lower, "buff"  ) ) return "fs ctl";
    if ( !strcmp( lower, "slab"  ) ) return "kernel";
    if ( !strcmp( lower, "cache" ) ) return "fs cache";
  } else if ( isPage ) {
    if ( !strcmp( lower, "in"  ) ) return "pgin";
    if ( !strcmp( lower, "out" ) ) return "pgout";
  } else if ( isBtry ) {
    if ( !strcmp( lower, "chrg" ) ) return "charge";
  }
  return lower;
}

void FieldMeter::drawGrosviewHeader( void ) {
  const GrosviewTheme &gv = parent_->gvTheme();
  if ( !dolegends_ || gv.titleRowH <= 0 )
    return;

  int bevel = gv.bevelSize;
  int rowTop = y_ - bevel - gv.titleRowH;
  int baseline = y_ - bevel - 3;

  parent_->clear( x_ - bevel, rowTop, width_ + 2 * bevel, gv.titleRowH );

  bool compactTitle = ( gv.titleRowH < parent_->textHeight() + 2 );
  parent_->useSmallFont( compactTitle );
  parent_->setForeground( gv.title );
  int titleX = x_ - bevel;

  char titleBuf[80];
  if ( !gv.swatches )
    formatGrosviewTitle( title_, titleBuf, sizeof(titleBuf) );
  else
    snprintf( titleBuf, sizeof(titleBuf), "%s", title_ ? title_ : "" );

  parent_->drawString( titleX, baseline, titleBuf );
  int titleW = compactTitle
    ? parent_->smallTextWidth( titleBuf )
    : parent_->textWidth( titleBuf );

  bool useRightBoxes = wantsGrosviewBoxes();
  bool showInlineUsed = ( dousedlegends_ && !useRightBoxes && !( gv.numericBoxes && print_ == PERCENT ) );
  int rightReserve = showInlineUsed ? ( parent_->smallTextWidth( "999.9M" ) + 6 ) : 0;
  int rightLimit = x_ + width_ + bevel - rightReserve;

  if ( docaptions_ && legend_ && legend_[0] != '\0' ) {
    int sx = titleX + titleW + 5;
    int swatchSize = 6;
    int swatchY = baseline - swatchSize;
    if ( swatchY < rowTop ) swatchY = rowTop;

    const char *p = legend_;
    for ( int i = 0; i < numfields_ && *p != '\0'; i++ ) {
      char buff[100];
      int n = 0;
      while ( *p != '\0' && *p != '/' && n < 98 ) {
        if ( *p == '\\' && *(p + 1) == '/' )
          p++;
        buff[n++] = *p++;
      }
      if ( *p == '/' )
        p++;
      buff[n] = '\0';
      if ( n == 0 )
        continue;

      if ( gv.swatches ) {
        parent_->useSmallFont( true );
        int labelW = parent_->smallTextWidth( buff, n );
        int itemW = swatchSize + 2 + labelW;
        if ( sx + itemW > rightLimit )
          break;
        parent_->setForeground( gv.barFrame );
        parent_->fillRect( sx, swatchY, swatchSize, swatchSize );
        parent_->setForeground( effectiveFieldColor(i) );
        parent_->fillRect( sx + 1, swatchY + 1, swatchSize - 2, swatchSize - 2 );
        parent_->setForeground( gv.legend );
        parent_->drawString( sx + swatchSize + 2, baseline, buff );
        sx += itemW + 6;
      } else {
        // Classic IRIX gr_osview style: bold italic lowercase colored words, space-separated.
        // Omit trailing idle/free legend word when it uses the neutral gray trough color
        // (matching SysAct/Gfx/Wait in gr_osview).
        if ( i == numfields_ - 1 && numfields_ > 1 && effectiveFieldColor(i) == gv.barBg )
          continue;

        char lower[100];
        for ( int k = 0; k <= n; k++ )
          lower[k] = (char)tolower( (unsigned char)buff[k] );
        const char *word = formatGrosviewField( title_, lower );
        int wordLen = strlen( word );

        parent_->useSmallFont( compactTitle );
        int labelW = compactTitle
          ? parent_->smallTextWidth( word, wordLen )
          : parent_->textWidth( word, wordLen );
        if ( sx + labelW > rightLimit )
          break;
        parent_->setForeground( effectiveFieldColor(i) );
        parent_->drawString( sx, baseline, word );
        sx += labelW + 5;
      }
    }
  }

  parent_->useSmallFont( false );
  if ( useRightBoxes )
    drawGrosviewBoxes( 1 );
  else if ( showInlineUsed )
    drawGrosviewUsed( 1 );
}

void FieldMeter::drawGrosviewBoxes( int mandatory ) {
  const GrosviewTheme &gv = parent_->gvTheme();
  if ( !wantsGrosviewBoxes() || gv.boxColW <= 0 )
    return;
  if ( !mandatory
       && fabs( total_ - lastBoxTotal_ ) < 1e-6
       && fabs( peakVal_ - lastBoxPeak_ ) < 1e-3
       && fabs( used_ - lastBoxUsed_ ) < 1e-3 )
    return;

  int bevel = gv.bevelSize;
  int boxX = x_ + width_ + bevel + 6;
  int boxW = gv.boxColW;
  int fontH = parent_->smallTextHeight();
  int ascent = parent_->smallTextAscent();

  char totalBuf[24], peakBuf[24], usedBuf[24];
  formatScaleVal( total_ > 0.0 ? total_ : 0.0, totalBuf, sizeof(totalBuf) );
  formatScaleVal( peakVal_ > 0.0 ? peakVal_ : 0.0, peakBuf, sizeof(peakBuf) );
  formatUsedStr( usedBuf, sizeof(usedBuf) );

  parent_->useSmallFont( true );

  // 1. Top box (aligned with header row): white text on black (total / limit)
  if ( gv.titleRowH > 0 ) {
    int topH = fontH + 2;
    if ( topH > gv.titleRowH - 1 ) topH = gv.titleRowH - 1;
    if ( topH < 8 ) topH = 8;
    int topY = y_ - bevel - topH - 1;
    parent_->setForeground( gv.boxBlack );
    parent_->fillRect( boxX, topY, boxW, topH );
    parent_->setForeground( gv.boxWhite );
    int tw = parent_->smallTextWidth( totalBuf );
    int tx = boxX + boxW - tw - 2;
    if ( tx < boxX + 1 ) tx = boxX + 1;
    int ty = topY + ( topH - fontH ) / 2 + ascent;
    parent_->drawString( tx, ty, totalBuf );
  }

  // 2 & 3. Stacked boxes beside the bar: upper = red-on-black (max), lower = black-on-white (sum)
  int outerY = y_ - bevel;
  int outerH = height_ + 2 * bevel;
  int midH = outerH / 2;
  int botH = outerH - midH;

  if ( midH >= 6 ) {
    parent_->setForeground( gv.boxBlack );
    parent_->fillRect( boxX, outerY, boxW, midH );
    parent_->setForeground( gv.maxColor );
    int pw = parent_->smallTextWidth( peakBuf );
    int px = boxX + boxW - pw - 2;
    if ( px < boxX + 1 ) px = boxX + 1;
    int py = outerY + ( midH - fontH ) / 2 + ascent;
    parent_->drawString( px, py, peakBuf );
  }

  if ( botH >= 6 ) {
    int botY = outerY + midH;
    parent_->setForeground( gv.boxWhite );
    parent_->fillRect( boxX, botY, boxW, botH );
    parent_->setForeground( gv.boxBlack );
    int uw = parent_->smallTextWidth( usedBuf );
    int ux = boxX + boxW - uw - 2;
    if ( ux < boxX + 1 ) ux = boxX + 1;
    int uy = botY + ( botH - fontH ) / 2 + ascent;
    parent_->drawString( ux, uy, usedBuf );
  }

  parent_->useSmallFont( false );
  lastBoxTotal_ = total_;
  lastBoxPeak_ = peakVal_;
  lastBoxUsed_ = used_;
  lastused_ = used_;
}

void FieldMeter::drawGrosviewUsed( int mandatory ) {
  const GrosviewTheme &gv = parent_->gvTheme();
  if ( !dousedlegends_ || gv.titleRowH <= 0 )
    return;
  if ( !mandatory && lastused_ == used_ )
    return;

  char buf[24];
  formatUsedStr( buf, sizeof(buf) );

  int bevel = gv.bevelSize;
  int rowTop = y_ - bevel - gv.titleRowH;
  int baseline = y_ - bevel - 3;
  int boxW = parent_->smallTextWidth( "999.9M" ) + 4;
  int rightEdge = x_ + width_ + bevel;
  int boxX = rightEdge - boxW;

  parent_->clear( boxX, rowTop, boxW, gv.titleRowH );
  parent_->useSmallFont( true );
  parent_->setForeground( usedcolor_ );
  int strW = parent_->smallTextWidth( buf );
  parent_->drawString( rightEdge - strW, baseline, buf );
  parent_->useSmallFont( false );
  lastused_ = used_;
}

void FieldMeter::drawGrosviewScale( void ) {
  const GrosviewTheme &gv = parent_->gvTheme();
  if ( !gv.drawTicks || gv.scaleRowH <= 0 )
    return;

  int bevel = gv.bevelSize;
  int scaleTop = y_ + height_ + bevel;
  parent_->clear( x_ - bevel, scaleTop, width_ + 2 * bevel, gv.scaleRowH );

  int ticks = gv.ticks;
  for ( int t = 0; t <= ticks; t++ ) {
    int tx = x_ + ( t * ( width_ - 1 ) ) / ticks;
    bool major = ( t == 0 || t == ticks || ( (ticks % 2 == 0) && t == ticks / 2 ) );
    int tickH = major ? 2 : 1;
    parent_->setForeground( gv.tick );
    parent_->drawLine( tx, scaleTop, tx, scaleTop + tickH - 1 );
  }

  if ( gv.drawAxisLabels ) {
    char leftLbl[24], midLbl[32], rightLbl[24];
    leftLbl[0] = midLbl[0] = rightLbl[0] = '\0';

    if ( isStripMode() ) {
      double span = stripSpanSecs();
      if ( span >= 120.0 )
        snprintf( leftLbl, sizeof(leftLbl), "-%.0fm", span / 60.0 );
      else if ( span >= 1.0 )
        snprintf( leftLbl, sizeof(leftLbl), "-%.0fs", span );
      else
        snprintf( leftLbl, sizeof(leftLbl), "-t" );

      char maxBuf[24];
      if ( print_ == PERCENT )
        snprintf( maxBuf, sizeof(maxBuf), "100%%" );
      else
        formatScaleVal( total_ > 0.0 ? total_ : 0.0, maxBuf, sizeof(maxBuf) );
      snprintf( midLbl, sizeof(midLbl), "0-%s", maxBuf );
      snprintf( rightLbl, sizeof(rightLbl), "now" );
    } else {
      snprintf( leftLbl, sizeof(leftLbl), "0" );
      if ( print_ == PERCENT ) {
        snprintf( midLbl, sizeof(midLbl), "50%%" );
        snprintf( rightLbl, sizeof(rightLbl), "100%%" );
      } else {
        double tot = ( total_ > 0.0 ) ? total_ : 0.0;
        formatScaleVal( tot * 0.5, midLbl, sizeof(midLbl) );
        formatScaleVal( tot, rightLbl, sizeof(rightLbl) );
      }
    }

    parent_->useSmallFont( true );
    parent_->setForeground( gv.tick );
    int baseline = scaleTop + 3 + parent_->smallTextAscent();
    int leftW = parent_->smallTextWidth( leftLbl );
    int midW = parent_->smallTextWidth( midLbl );
    int rightW = parent_->smallTextWidth( rightLbl );

    parent_->drawString( x_, baseline, leftLbl );
    int rightX = x_ + width_ - rightW;
    if ( rightX > x_ + leftW + 4 )
      parent_->drawString( rightX, baseline, rightLbl );

    int midX = x_ + ( width_ - midW ) / 2;
    if ( midLbl[0] != '\0' && midX > x_ + leftW + 4 && midX + midW + 4 < rightX )
      parent_->drawString( midX, baseline, midLbl );

    parent_->useSmallFont( false );
  }

  lastScaleTotal_ = total_;
}

void FieldMeter::drawGrosviewLimitNotches( double activeFrac ) {
  const GrosviewTheme &gv = parent_->gvTheme();
  if ( !gv.showLimits || limitFrac_ <= 0.0 || limitFrac_ > 1.0 )
    return;

  int bevel = gv.bevelSize;
  bool exceeded = ( activeFrac >= limitFrac_ );
  parent_->setForeground( gv.limColor );

  if ( isStripMode() ) {
    int ly = y_ + height_ - 1 - (int)( limitFrac_ * ( height_ - 1 ) + 0.5 );
    parent_->drawLine( x_ - bevel, ly, x_ - 1, ly );
    parent_->drawLine( x_ + width_, ly, x_ + width_ + bevel - 1, ly );
    if ( exceeded && height_ >= 6 ) {
      if ( ly > y_ ) {
        parent_->drawLine( x_ - bevel, ly - 1, x_ - 1, ly - 1 );
        parent_->drawLine( x_ + width_, ly - 1, x_ + width_ + bevel - 1, ly - 1 );
      }
    }
  } else {
    int lx = x_ + (int)( limitFrac_ * ( width_ - 1 ) + 0.5 );
    parent_->drawLine( lx, y_ - bevel, lx, y_ - 1 );
    parent_->drawLine( lx, y_ + height_, lx, y_ + height_ + bevel - 1 );
    if ( exceeded && lx > x_ && lx < x_ + width_ - 1 ) {
      parent_->drawLine( lx - 1, y_ - bevel, lx - 1, y_ - 1 );
      parent_->drawLine( lx + 1, y_ - bevel, lx + 1, y_ - 1 );
    }
  }
}

void FieldMeter::drawGrosviewBarFields( int mandatory ) {
  if ( total_ <= 0.0 || width_ <= 0 || height_ <= 0 )
    return;

  const GrosviewTheme &gv = parent_->gvTheme();
  double activeFrac = computeActiveFrac();
  updatePeak( activeFrac );

  if ( gv.drawAxisLabels && fabs( total_ - lastScaleTotal_ ) > 1e-6 )
    drawGrosviewScale();

  int peakPx = ( gv.showPeaks && peakFrac_ > 0.005 )
    ? (int)( peakFrac_ * ( width_ - 1 ) + 0.5 )
    : -1;
  if ( peakPx >= width_ ) peakPx = width_ - 1;

  bool changed = ( mandatory != 0 ) || ( peakPx != lastPeakPx_ );
  int curX = 0;
  for ( int i = 0; i < numfields_; i++ ) {
    int tw = (int)( 0.5 + fabs( ( width_ * fields_[i] ) / total_ ) );
    if ( curX + tw > width_ )
      tw = width_ - curX;
    if ( i == numfields_ - 1 )
      tw = width_ - curX;
    if ( tw != lastvals_[i] || curX != lastx_[i] )
      changed = true;
    lastvals_[i] = tw;
    lastx_[i] = curX;
    curX += tw;
  }
  lastPeakPx_ = peakPx;

  if ( !changed ) {
    if ( wantsGrosviewBoxes() )
      drawGrosviewBoxes( 0 );
    else if ( dousedlegends_ && !( gv.numericBoxes && print_ == PERCENT ) )
      drawGrosviewUsed( 0 );
    return;
  }

  bool buffered = parent_->beginBuffer( width_, height_ );
  int ox = buffered ? 0 : x_;
  int oy = buffered ? 0 : y_;

  parent_->setForeground( gv.barBg );
  parent_->fillRect( ox, oy, width_, height_ );

  int activeEndX = 0;
  for ( int i = 0; i < numfields_; i++ ) {
    int tw = lastvals_[i];
    int fx = lastx_[i];
    if ( tw > 0 ) {
      parent_->setForeground( effectiveFieldColor(i) );
      parent_->fillRect( ox + fx, oy, tw, height_ );
    }
    if ( i < numfields_ - 1 )
      activeEndX = fx + tw;
  }

  // Subtle vertical scale grid lines inside the empty/idle trough (beveled mode only)
  if ( gv.bevel && gv.ticks > 1 && height_ >= 4 ) {
    parent_->setForeground( gv.grid );
    for ( int t = 1; t < gv.ticks; t++ ) {
      int gx = ( t * ( width_ - 1 ) ) / gv.ticks;
      if ( gx > activeEndX + 1 )
        parent_->drawTargetLine( ox + gx, oy, ox + gx, oy + height_ - 1 );
    }
  }

  // Threshold / limit dashed line (limcolor)
  if ( gv.showLimits && limitFrac_ > 0.0 && limitFrac_ <= 1.0 ) {
    int lx = ox + (int)( limitFrac_ * ( width_ - 1 ) + 0.5 );
    parent_->setLineDashed( true );
    parent_->setForeground( gv.limColor );
    parent_->drawTargetLine( lx, oy, lx, oy + height_ - 1 );
    parent_->setLineDashed( false );
  }

  // Sliding peak / high-water marker (maxcolor)
  if ( peakPx >= 0 ) {
    int px = peakPx;
    if ( px < 1 ) px = 1;
    if ( px > width_ - 2 ) px = width_ - 2;
    // 1px dark contrast halo on left of peak bar so it stays crisp on any segment color
    parent_->setForeground( gv.barShadow );
    parent_->drawTargetLine( ox + px - 1, oy, ox + px - 1, oy + height_ - 1 );
    // 2px bright peak indicator + 4px top T-cap
    parent_->setForeground( gv.maxColor );
    parent_->fillRect( ox + px, oy, 2, height_ );
    if ( height_ >= 5 ) {
      int capX = ( px > 0 ) ? ( px - 1 ) : 0;
      int capW = ( capX + 4 <= width_ ) ? 4 : ( width_ - capX );
      parent_->fillRect( ox + capX, oy, capW, 2 );
    }
  }

  if ( buffered )
    parent_->endBuffer( x_, y_, width_, height_ );

  if ( wantsGrosviewBoxes() )
    drawGrosviewBoxes( mandatory );
  else if ( dousedlegends_ && !( gv.numericBoxes && print_ == PERCENT ) )
    drawGrosviewUsed( mandatory );
}
