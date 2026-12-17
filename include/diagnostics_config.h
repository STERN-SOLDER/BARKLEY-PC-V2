#pragma once
                                                                              
                                                                               
#ifndef BPC_ENABLE_DIAGNOSTICS
#define BPC_ENABLE_DIAGNOSTICS 1
#endif
#if BPC_ENABLE_DIAGNOSTICS != 0 && BPC_ENABLE_DIAGNOSTICS != 1
#error "BPC_ENABLE_DIAGNOSTICS must be 0 or 1"
#endif
