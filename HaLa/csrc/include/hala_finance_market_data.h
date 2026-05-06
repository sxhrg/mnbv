#ifndef HALA_FINANCE_MARKET_DATA_PUBLIC_H
#define HALA_FINANCE_MARKET_DATA_PUBLIC_H

/*
 * Public shim for the finance market-data foundation native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/finance/hala_finance_market_data.h"

#endif /* HALA_FINANCE_MARKET_DATA_PUBLIC_H */
