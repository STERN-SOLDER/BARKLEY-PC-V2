#pragma once
#include "wifi_transfer_raster.h"
namespace WiFiTransferScreen {void reset();void invalidate();void draw(const WiFiTransferRaster::Model& model,bool urlQR=false,bool force=false);}
