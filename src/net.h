/* Fetch the latest spot prices over HTTPS (libcurl) and parse them (cJSON). */
#ifndef SPOT_CLOCK_NET_H
#define SPOT_CLOCK_NET_H

#include "prices.h"
#include <stdbool.h>

/* Initialise libcurl once. Must be called before net_fetch_latest_prices()
 * when fetching from a background thread (curl_global_init is not
 * thread-safe). Safe to call multiple times. */
void net_init(void);

/* GET https://api.porssisahko.net/v2/latest-prices.json with a 15 s timeout.
 * On success allocates a slot array (*out_slots, free() it) and sets
 * *out_count; returns true. On any failure returns false and leaves the
 * outputs untouched (the caller keeps the previous cache). */
bool net_fetch_latest_prices(price_slot_t **out_slots, int *out_count);

#endif /* SPOT_CLOCK_NET_H */