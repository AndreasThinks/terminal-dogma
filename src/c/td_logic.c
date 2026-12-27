#include "td_logic.h"

#include <stdio.h>
#include <string.h>

/* ---------- Settings ---------- */

static const int s_defaults[TD_SETTING_COUNT] = {
  TD_CLOCK_SYSTEM, TD_LAYOUT_STEPS_WEATHER, TD_ACCENT_RED, TD_TEMP_C, TD_SYNC_FRESHNESS,
  TD_MOTION_FULL, TD_SHAKE_HEART, TD_FX_SYNC_GRAPH, TD_VIBE_OFF, 0, TD_HERMES_OFF, TD_LOOK_OFF,
};
static const int s_max[TD_SETTING_COUNT] = {
  TD_CLOCK_12H, TD_LAYOUT_STEPS_BATTERY, TD_ACCENT_CYAN, TD_TEMP_F, TD_SYNC_PACE,
  TD_MOTION_FULL, TD_SHAKE_HERMES, TD_FX_SHUFFLE, TD_VIBE_ON, TD_TZ2_CITY_COUNT - 1, TD_HERMES_ON, TD_LOOK_MAGI,
};

int td_setting_default(int id) {
  return (id >= 0 && id < TD_SETTING_COUNT) ? s_defaults[id] : 0;
}

void td_settings_defaults(TdSettings *s) {
  for (int i = 0; i < TD_SETTING_COUNT; i++) s->v[i] = s_defaults[i];
}

int td_setting_clamp(int id, int value) {
  if (id < 0 || id >= TD_SETTING_COUNT) return 0;
  return (value >= 0 && value <= s_max[id]) ? value : s_defaults[id];
}

uint32_t td_settings_load(TdSettings *s, const int *stored, uint32_t present_mask, int stored_schema) {
  uint32_t write_mask = 0;
  for (int i = 0; i < TD_SETTING_COUNT; i++) {
    s->v[i] = (present_mask & (1u << i)) ? td_setting_clamp(i, stored[i]) : s_defaults[i];
  }
  /* 1 -> 2: animations added. Pin the default explicitly so a later default change
   * cannot silently alter an upgraded install. */
  if (stored_schema < 2 && !(present_mask & (1u << TD_SET_MOTION))) {
    s->v[TD_SET_MOTION] = s_defaults[TD_SET_MOTION];
    write_mask |= 1u << TD_SET_MOTION;
  }
  /* 3 -> 4: make heart rate the default. Schema 3 persisted the old Off default,
   * so migrate that value; preserve all other existing choices. */
  if (stored_schema < 4) {
    for (int i = TD_SET_SHAKE; i <= TD_SET_SHAKE_FX; i++) {
      if (present_mask & (1u << i)) continue;
      s->v[i] = s_defaults[i];
      write_mask |= 1u << i;
    }
    if ((present_mask & (1u << TD_SET_SHAKE)) && s->v[TD_SET_SHAKE] == TD_SHAKE_OFF) {
      s->v[TD_SET_SHAKE] = TD_SHAKE_HEART;
      write_mask |= 1u << TD_SET_SHAKE;
    }
  }
  return write_mask;
}

uint32_t td_settings_diff(const TdSettings *a, const TdSettings *b) {
  uint32_t mask = 0;
  for (int i = 0; i < TD_SETTING_COUNT; i++) {
    if (a->v[i] != b->v[i]) mask |= 1u << i;
  }
  return mask;
}

/* ---------- Weather ---------- */

TdWeatherState td_weather_state(bool have, int64_t ts, int64_t now) {
  if (!have || ts <= 0) return TD_WX_NONE;
  int64_t age = now - ts;
  if (age < -TD_WEATHER_SKEW_S) return TD_WX_STALE; /* clock moved back: age unknown */
  if (age >= TD_WEATHER_EXPIRE_S) return TD_WX_NONE;
  if (age >= TD_WEATHER_STALE_S) return TD_WX_STALE;
  return TD_WX_FRESH;
}

int td_sync_freshness_pct(bool have, int64_t ts, int64_t now) {
  if (!have || ts <= 0) return 0;
  int64_t age = now - ts;
  if (age < 0) age = 0;
  if (age >= TD_SYNC_DRAIN_S) return 0;
  return (int)(100 - (age * 100) / TD_SYNC_DRAIN_S);
}

int64_t td_weather_accept_ts(bool has_msg_ts, int64_t msg_ts, int64_t now) {
  if (!has_msg_ts || msg_ts <= 0 || msg_ts > now) return now;
  if (now - msg_ts > TD_WEATHER_EXPIRE_S) return now - TD_WEATHER_EXPIRE_S;
  return msg_ts;
}

bool td_weather_is_recovery(TdWeatherState before, TdWeatherState after) {
  return before != TD_WX_FRESH && after == TD_WX_FRESH;
}

int td_weather_backoff_s(int attempts) {
  /* 2, 4, 8, 16, then every 30 minutes. */
  if (attempts <= 0) return 0;
  if (attempts >= 5) return 30 * 60;
  return (60 << attempts);
}

bool td_weather_should_request(const TdWeatherSched *s, bool connected, bool have, int64_t ts,
                               int64_t now) {
  if (!connected) return false;
  bool need = td_weather_state(have, ts, now) != TD_WX_FRESH || (now - ts) >= TD_WEATHER_REFRESH_S;
  if (!need) return false;
  if (s->attempts <= 0 || s->last_attempt > now) return true;
  return (now - s->last_attempt) >= td_weather_backoff_s(s->attempts);
}

void td_weather_note_attempt(TdWeatherSched *s, int64_t now) {
  s->last_attempt = now;
  if (s->attempts < 100) s->attempts++;
}

void td_weather_note_success(TdWeatherSched *s) {
  s->attempts = 0;
}

void td_weather_note_reconnect(TdWeatherSched *s) {
  s->attempts = 0;
}

/* ---------- Hourly forecast ---------- */

int td_forecast_first(const TdForecast *f, int64_t now) {
  if (!f || f->start <= 0 || f->count == 0 || f->count > TD_FC_SLOTS) return -1;
  if (td_weather_state(true, f->ts, now) == TD_WX_NONE) return -1;
  int64_t since = now - f->start;
  int first = since < 0 ? 0 : (int)(since / 3600);
  return first < f->count ? first : -1;
}

int td_forecast_shown(const TdForecast *f, int first) {
  if (first < 0) return 0;
  int n = f->count - first;
  return n > TD_FC_SHOWN ? TD_FC_SHOWN : n;
}

int td_forecast_rain_at(const TdForecast *f, int first) {
  int n = td_forecast_shown(f, first);
  for (int i = 0; i < n; i++) {
    if (f->rain_pct[first + i] >= TD_FC_RAIN_PCT) return i;
  }
  return -1;
}

const char *td_wmo_label(int code) {
  if (code < 0) return "--";
  if (code <= 1) return "CLEAR";
  if (code <= 3) return "CLOUD";
  if (code == 45 || code == 48) return "FOG";
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return "RAIN";
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "SNOW";
  if (code >= 95 && code <= 99) return "STORM";
  return "--";
}

int td_temp_in_unit(int temp_c, int unit) {
  if (unit != TD_TEMP_F) return temp_c;
  return ((temp_c * 9) + (temp_c >= 0 ? 2 : -2)) / 5 + 32;
}

/* ---------- Heart-rate history ---------- */

TdHrStats td_hr_stats(const int16_t *bpm, int n) {
  TdHrStats st = {0, 0, 0, 0};
  int sum = 0;
  for (int i = 0; i < n; i++) {
    int v = bpm[i];
    if (v <= 0) continue;
    if (!st.count || v < st.min) st.min = v;
    if (!st.count || v > st.max) st.max = v;
    sum += v;
    st.count++;
  }
  if (st.count) st.avg = (sum + st.count / 2) / st.count;
  return st;
}

void td_hr_accum_add(TdHrAccum *acc, int64_t window_start, int64_t minute_utc, int bpm, bool invalid) {
  if (!acc || invalid || bpm <= 0 || bpm >= 255 || minute_utc < window_start) return;
  int64_t i = (minute_utc - window_start) / TD_HR_BUCKET_S;
  if (i >= TD_HR_BUCKETS) return;
  acc->sum[i] += bpm;
  acc->n[i]++;
}

void td_hr_accum_finish(const TdHrAccum *acc, int16_t *bpm) {
  for (int i = 0; i < TD_HR_BUCKETS; i++) {
    bpm[i] = acc->n[i] ? (int16_t)((acc->sum[i] + acc->n[i] / 2) / acc->n[i]) : 0;
  }
}

int td_scale_y(int v, int lo, int hi, int y_top, int y_bottom) {
  int span = y_bottom - y_top;
  int margin = span / 10;
  if (hi <= lo) return (y_top + y_bottom) / 2;
  if (v < lo) v = lo;
  if (v > hi) v = hi;
  return y_bottom - margin - ((v - lo) * (span - 2 * margin)) / (hi - lo);
}

/* ---------- Steps pace ---------- */

static int pct_of(int32_t v, int32_t of) {
  if (of <= 0 || v <= 0) return 0;
  if (v >= of) return 100;
  return (int)(((int64_t)v * 100) / of);
}

int td_pace_fill_pct(const TdPace *p) {
  return (p && p->valid) ? pct_of(p->today, p->typical_day) : 0;
}

int td_pace_marker_pct(const TdPace *p) {
  return (p && p->valid) ? pct_of(p->typical_now, p->typical_day) : -1;
}

void td_format_pace(char *buf, size_t n, const TdPace *p) {
  if (!p || !p->valid || p->today < 0 || p->typical_now < 0) {
    snprintf(buf, n, "--");
    return;
  }
  int32_t diff = p->today - p->typical_now;
  int32_t mag = diff < 0 ? -diff : diff;
  if (mag * 100 <= p->typical_now || mag == 0) {
    snprintf(buf, n, "ON PACE");
    return;
  }
  char num[12];
  td_format_steps(num, sizeof(num), (TdReading){true, mag});
  snprintf(buf, n, "%s %s", num, diff < 0 ? "BEHIND" : "AHEAD");
}

/* ---------- Second time zone ---------- */

/* Same order as TZ2_CITIES in src/pkjs/phone.js. */
static const char *const s_tz2_labels[TD_TZ2_CITY_COUNT] = {
  "", "LON", "PAR", "ATH", "DXB", "DEL", "SIN", "HKG", "TYO", "SYD",
  "AKL", "HNL", "LAX", "DEN", "CHI", "NYC", "SAO", "UTC",
};

const char *td_tz2_label(int index) {
  return (index > 0 && index < TD_TZ2_CITY_COUNT) ? s_tz2_labels[index] : "";
}

bool td_tz2_offset_valid(int offset_min) {
  return offset_min >= -12 * 60 && offset_min <= 14 * 60;
}

TdTz2Action td_tz2_apply(bool city_changed, bool has_offset, int offset_min) {
  if (has_offset) return td_tz2_offset_valid(offset_min) ? TD_TZ2_SET : TD_TZ2_CLEAR;
  return city_changed ? TD_TZ2_CLEAR : TD_TZ2_KEEP;
}

void td_format_tz2(char *buf, size_t n, int index, int64_t utc_now, int offset_min, bool use_24h) {
  const char *label = td_tz2_label(index);
  if (!label[0] || !td_tz2_offset_valid(offset_min)) {
    if (n) buf[0] = '\0';
    return;
  }
  int64_t local = utc_now + (int64_t)offset_min * 60;
  int64_t day_s = local % 86400;
  if (day_s < 0) day_s += 86400;
  int hour = (int)(day_s / 3600), min = (int)((day_s / 60) % 60);
  char t[8], mer[3];
  td_format_time(t, sizeof(t), mer, hour, min, use_24h);
  snprintf(buf, n, "%s %s%s", label, t, mer);
}

/* ---------- Sunrise and sunset ---------- */

int64_t td_sun_next(int64_t sunrise, int64_t sunset, int64_t now, bool *is_sunset) {
  bool rise_ok = sunrise > now, set_ok = sunset > now;
  if (!rise_ok && !set_ok) return 0;
  bool pick_set = set_ok && (!rise_ok || sunset < sunrise);
  if (is_sunset) *is_sunset = pick_set;
  return pick_set ? sunset : sunrise;
}

/* ---------- Hermes ---------- */

bool td_hermes_fresh(const TdHermes *h, int64_t now) {
  if (!h || h->received <= 0) return false;
  int64_t age = now - h->received;
  return age >= -TD_WEATHER_SKEW_S && age < TD_HERMES_STALE_S;
}

bool td_hermes_approval_live(const TdHermes *h, int64_t now) {
  if (!td_hermes_fresh(h, now) || h->approvals <= 0 || !h->approval[0]) return false;
  int64_t asked = h->approval_at > 0 ? h->approval_at : h->received;
  int64_t age = now - asked;
  return age >= -TD_WEATHER_SKEW_S && age < TD_HERMES_APPROVAL_TTL_S;
}

TdHermesTag td_hermes_tag(const TdHermes *h, int64_t now, char *buf, size_t n) {
  if (n) buf[0] = '\0';
  if (!td_hermes_fresh(h, now)) return TD_HTAG_NONE;
  /* someone waiting on you outranks unread replies, which outrank work in progress */
  if (h->state == TD_HSTATE_WAITING || td_hermes_approval_live(h, now)) {
    snprintf(buf, n, "WAITING");
    return TD_HTAG_WAITING;
  }
  if (h->unread > 0) {
    snprintf(buf, n, "%d UNREAD", h->unread > 99 ? 99 : h->unread);
    return TD_HTAG_UNREAD;
  }
  if (h->state == TD_HSTATE_WORKING) {
    snprintf(buf, n, "MAGI ...");
    return TD_HTAG_WORKING;
  }
  return TD_HTAG_NONE;
}

bool td_hermes_ticker(const TdHermes *h, int64_t now, char *buf, size_t n, int max_chars) {
  static const char prefix[] = "HERMES // ";
  if (n) buf[0] = '\0';
  if (!td_hermes_fresh(h, now) || h->unread <= 0 || !h->reply[0]) return false;
  int plen = (int)sizeof(prefix) - 1;
  if (max_chars <= plen || (size_t)plen + 2 > n) return false;
  memcpy(buf, prefix, (size_t)plen);
  int len = plen;
  bool space = false;
  for (const char *c = h->reply; *c && len < max_chars && (size_t)len < n - 1; c++) {
    unsigned char ch = (unsigned char)*c;
    if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
      space = len > plen;
      continue;
    }
    if (ch >= 0x80) continue; /* the HUD font is ASCII only; drop the bytes of other characters */
    if (space) {
      buf[len++] = ' ';
      space = false;
      if (len >= max_chars || (size_t)len >= n - 1) break;
    }
    buf[len++] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 'a' + 'A') : (char)ch;
  }
  while (len > plen && buf[len - 1] == ' ') len--;
  buf[len] = '\0';
  return len > plen;
}

void td_format_age(char *buf, size_t n, int64_t age_s) {
  if (age_s < 60) snprintf(buf, n, "NOW");
  else if (age_s < 3600) snprintf(buf, n, "%dM AGO", (int)(age_s / 60));
  else snprintf(buf, n, "%dH AGO", (int)(age_s / 3600));
}

void td_copy_utf8(char *dst, size_t n, const char *src) {
  if (!n) return;
  size_t len = 0;
  if (src) {
    while (src[len] && len < n - 1) len++;
    /* back off to a character boundary if the cut landed inside a multi-byte sequence */
    if (src[len] && len > 0) {
      size_t i = len;
      while (i > 0 && ((unsigned char)src[i] & 0xC0) == 0x80) i--;
      len = i;
    }
    memcpy(dst, src, len);
  }
  dst[len] = '\0';
}

/* ---------- Tiny HUD font ---------- */

static const uint8_t *glyph(char c) {
  static const uint8_t A[5] = {2, 5, 7, 5, 5}, B[5] = {6, 5, 6, 5, 6}, C[5] = {7, 4, 4, 4, 7},
    D[5] = {6, 5, 5, 5, 6}, E[5] = {7, 4, 6, 4, 7}, F[5] = {7, 4, 6, 4, 4}, G[5] = {7, 4, 5, 5, 7},
    H[5] = {5, 5, 7, 5, 5}, I[5] = {7, 2, 2, 2, 7}, J[5] = {1, 1, 1, 5, 7}, K[5] = {5, 5, 6, 5, 5},
    L[5] = {4, 4, 4, 4, 7}, M[5] = {5, 7, 7, 5, 5}, N[5] = {6, 5, 5, 5, 5}, O[5] = {7, 5, 5, 5, 7},
    P[5] = {6, 5, 6, 4, 4}, Q[5] = {7, 5, 5, 7, 1}, R[5] = {6, 5, 6, 5, 5}, S[5] = {7, 4, 7, 1, 7},
    T[5] = {7, 2, 2, 2, 2}, U[5] = {5, 5, 5, 5, 7}, V[5] = {5, 5, 5, 5, 2}, W[5] = {5, 5, 7, 7, 5},
    X[5] = {5, 5, 2, 5, 5}, Y[5] = {5, 5, 2, 2, 2}, Z[5] = {7, 1, 2, 4, 7};
  static const uint8_t D0[5] = {7, 5, 5, 5, 7}, D1[5] = {2, 6, 2, 2, 7}, D2[5] = {7, 1, 7, 4, 7},
    D3[5] = {7, 1, 7, 1, 7}, D4[5] = {5, 5, 7, 1, 1}, D5[5] = {7, 4, 7, 1, 7}, D6[5] = {7, 4, 7, 5, 7},
    D7[5] = {7, 1, 1, 1, 1}, D8[5] = {7, 5, 7, 5, 7}, D9[5] = {7, 5, 7, 1, 7};
  static const uint8_t DASH[5] = {0, 0, 7, 0, 0}, SLASH[5] = {1, 1, 2, 4, 4}, COLON[5] = {0, 2, 0, 2, 0},
    PLUS[5] = {0, 2, 7, 2, 0}, DOT[5] = {0, 0, 0, 0, 2}, SPACE[5] = {0, 0, 0, 0, 0};
  static const uint8_t *const letters[26] = {A, B, C, D, E, F, G, H, I, J, K, L, M,
                                              N, O, P, Q, R, S, T, U, V, W, X, Y, Z};
  static const uint8_t *const digits[10] = {D0, D1, D2, D3, D4, D5, D6, D7, D8, D9};
  if (c >= 'a' && c <= 'z') c -= 32;
  if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
  if (c >= '0' && c <= '9') return digits[c - '0'];
  switch (c) {
    case '-': return DASH;
    case '/': return SLASH;
    case ':': return COLON;
    case '+': return PLUS;
    case '.': return DOT;
    case ' ': return SPACE;
    default: return NULL;
  }
}

uint8_t td_glyph_row(char c, int row) {
  const uint8_t *g = glyph(c);
  return (g && row >= 0 && row < 5) ? g[row] : 0;
}

bool td_glyph_known(char c) {
  return glyph(c) != NULL;
}

/* ---------- Health, power, clock, link ---------- */

void td_format_steps(char *buf, size_t n, TdReading steps) {
  if (!steps.valid || steps.value < 0) {
    snprintf(buf, n, "--");
  } else if (steps.value >= 1000) {
    snprintf(buf, n, "%d,%03d", (int)(steps.value / 1000), (int)(steps.value % 1000));
  } else {
    snprintf(buf, n, "%d", (int)steps.value);
  }
}

void td_format_hr(char *buf, size_t n, TdReading hr) {
  if (!hr.valid || hr.value <= 0) {
    snprintf(buf, n, "--");
  } else {
    snprintf(buf, n, "%d", (int)hr.value);
  }
}

int td_steps_pct(TdReading steps, int goal) {
  if (!steps.valid || steps.value <= 0 || goal <= 0) return 0;
  if (steps.value >= goal) return 100;
  return (int)((steps.value * 100) / goal);
}

void td_format_weather(char *buf, size_t n, TdWeatherState st, int temp_c, int unit) {
  if (st == TD_WX_NONE) {
    snprintf(buf, n, "--°");
  } else if (unit == TD_TEMP_F) {
    int f = ((temp_c * 9) + (temp_c >= 0 ? 2 : -2)) / 5 + 32;
    snprintf(buf, n, "%d°F", f);
  } else {
    snprintf(buf, n, "%d°C", temp_c);
  }
}

TdBattState td_battery_state(int pct, bool charging, bool plugged) {
  if (charging) return TD_BATT_CHARGING;
  if (plugged) return TD_BATT_PLUGGED;
  if (pct <= TD_BATT_CRITICAL_PCT) return TD_BATT_CRITICAL;
  if (pct <= TD_BATT_LOW_PCT) return TD_BATT_LOW;
  return TD_BATT_NORMAL;
}

void td_format_power(char *buf, size_t n, int pct, TdBattState st) {
  const char *tag = "PWR";
  switch (st) {
    case TD_BATT_CHARGING: tag = "CHG"; break;
    case TD_BATT_PLUGGED: tag = "EXT"; break;
    case TD_BATT_LOW:
    case TD_BATT_CRITICAL: tag = "LOW"; break;
    default: break;
  }
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  snprintf(buf, n, "%s %d%%", tag, pct);
}

void td_format_time(char *time_buf, size_t n, char meridiem[3], int hour, int min, bool use_24h) {
  if (use_24h) {
    snprintf(time_buf, n, "%02d:%02d", hour, min);
    meridiem[0] = '\0';
    return;
  }
  int h12 = hour % 12;
  if (h12 == 0) h12 = 12;
  snprintf(time_buf, n, "%d:%02d", h12, min);
  meridiem[0] = hour < 12 ? 'A' : 'P';
  meridiem[1] = 'M';
  meridiem[2] = '\0';
}

bool td_link_update(TdLink *l, bool connected, int64_t now) {
  bool meaningful = false;
  if (connected && !l->connected) {
    meaningful = l->lost_at > 0 && (now - l->lost_at) >= TD_LINK_MEANINGFUL_OUTAGE_S;
    l->lost_at = 0;
  } else if (!connected && l->connected) {
    l->lost_at = now;
    l->alert_done = false;
  }
  if (connected) l->alert_done = false;
  l->connected = connected;
  return meaningful;
}

bool td_link_alert_showing(const TdLink *l, int64_t now) {
  if (l->connected || l->lost_at <= 0) return false;
  int64_t age = now - l->lost_at;
  return age >= 0 && age < TD_LINK_ALERT_SHOW_S;
}

bool td_link_should_buzz(const TdLink *l, int vibe_setting, bool quiet_time) {
  return vibe_setting == TD_VIBE_ON && !l->connected && !l->alert_done && !quiet_time;
}

int td_link_alert_delay_s(const TdLink *l, int vibe_setting, int64_t now) {
  if (vibe_setting != TD_VIBE_ON || l->connected || l->alert_done) return -1;
  int64_t left = l->lost_at + TD_LINK_ALERT_DELAY_S - now;
  return left < 1 ? 1 : (left > TD_LINK_ALERT_DELAY_S ? TD_LINK_ALERT_DELAY_S : (int)left);
}

void td_link_alert_done(TdLink *l) {
  l->alert_done = true;
}

bool td_link_resume(TdLink *l, int64_t lost_at_marker, int64_t now) {
  if (l->connected || lost_at_marker <= 0 || lost_at_marker > now ||
      now - lost_at_marker >= TD_LINK_ALERT_MEMORY_S) return false;
  l->lost_at = lost_at_marker;
  l->alert_done = true;
  return true;
}

/* ---------- MAGI checks ---------- */

TdVote td_vote_power(int pct, bool charging) {
  return (charging || pct > TD_BATT_LOW_PCT) ? TD_VOTE_PASS : TD_VOTE_LOW;
}

TdVote td_vote_link(bool connected) {
  return connected ? TD_VOTE_PASS : TD_VOTE_LOST;
}

TdVote td_vote_data(TdWeatherState st) {
  switch (st) {
    case TD_WX_FRESH: return TD_VOTE_PASS;
    case TD_WX_STALE: return TD_VOTE_OLD;
    default: return TD_VOTE_NONE;
  }
}

const char *td_vote_label(TdVote v) {
  switch (v) {
    case TD_VOTE_PASS: return "PASS";
    case TD_VOTE_LOW: return "LOW";
    case TD_VOTE_LOST: return "LOST";
    case TD_VOTE_OLD: return "OLD";
    case TD_VOTE_NONE: return "NONE";
    default: return "";
  }
}

/* ---------- Transition state machine ---------- */

/* BOOT: the HUD builds in stages (drawn by the watchface); the triad occupies the
 * logo area and each check resolves just after its module is up: PWR after the
 * chevrons, LINK after the BIO/SYNC rows, DATA after the weather column. */
static const TdMagiTimeline s_boot_timeline = {
  .open_start = 100, .open_end = 300,
  .vote_ms = {800, 950, 1150},
  .close_start = 1450, .close_end = 1600,
  .duration = 1800,
};
/* MAGI: the rest of the face stays as is; only the logo area changes. */
static const TdMagiTimeline s_magi_timeline = {
  .open_start = 100, .open_end = 250,
  .vote_ms = {450, 550, 650},
  .close_start = 950, .close_end = 1100,
  .duration = 1250,
};

const TdMagiTimeline *td_magi_timeline(TdAnimKind kind) {
  if (kind == TD_ANIM_BOOT) return &s_boot_timeline;
  if (kind == TD_ANIM_MAGI) return &s_magi_timeline;
  return NULL;
}

int td_anim_max_steps(TdAnimKind kind) {
  const TdMagiTimeline *tl = td_magi_timeline(kind);
  /* Hard bound even if every clock delta were tiny: twice the nominal frame count. */
  return tl ? (2 * tl->duration) / TD_FRAME_MS + 4 : 0;
}

void td_anim_init(TdAnim *a, int64_t persisted_last_full_s) {
  memset(a, 0, sizeof(*a));
  a->last_full_s = persisted_last_full_s;
  a->last_any_s = persisted_last_full_s;
}

static bool within(int64_t last, int64_t now, int64_t window) {
  /* A timestamp in the future means the clock moved back: treat as expired. */
  return last > 0 && last <= now + 60 && (now - last) < window;
}

TdDecision td_anim_trigger(TdAnim *a, TdTrigger trig, const TdAnimEnv *env, int64_t now,
                           bool *persist_full) {
  if (persist_full) *persist_full = false;
  if (env->motion == TD_MOTION_OFF) return TD_DECIDE_SKIP_OFF;
  if (a->kind != TD_ANIM_NONE) return TD_DECIDE_SKIP_BUSY;
  if (!env->charging && env->battery_pct <= TD_BATT_CRITICAL_PCT) return TD_DECIDE_SKIP_BATTERY;

  TdAnimKind kind;
  if (trig == TD_TRIG_LAUNCH) {
    if (within(a->last_full_s, now, TD_FULL_COOLDOWN_S)) return TD_DECIDE_SKIP_COOLDOWN;
    bool low = !env->charging && env->battery_pct <= TD_BATT_LOW_PCT;
    kind = (env->motion == TD_MOTION_FULL && !env->obstructed && !low) ? TD_ANIM_BOOT : TD_ANIM_MAGI;
    a->last_full_s = now;
    if (persist_full) *persist_full = true;
  } else {
    if (within(a->last_any_s, now, TD_RECOVERY_COOLDOWN_S)) return TD_DECIDE_SKIP_COOLDOWN;
    kind = TD_ANIM_MAGI;
  }
  a->kind = kind;
  a->t_ms = 0;
  a->steps = 0;
  for (int i = 0; i < TD_CHECK_COUNT; i++) a->votes[i] = TD_VOTE_PENDING;
  a->last_any_s = now;
  return TD_DECIDE_START;
}

bool td_anim_step(TdAnim *a, int dt_ms) {
  if (a->kind == TD_ANIM_NONE) return false;
  if (dt_ms < 0 || dt_ms > TD_MAX_DT_MS) dt_ms = TD_FRAME_MS;
  a->t_ms += dt_ms;
  a->steps++;
  if (a->t_ms >= td_magi_timeline(a->kind)->duration || a->steps >= td_anim_max_steps(a->kind)) {
    a->kind = TD_ANIM_NONE;
    return false;
  }
  return true;
}

void td_anim_cancel(TdAnim *a) {
  a->kind = TD_ANIM_NONE;
}

bool td_anim_should_abort(const TdAnim *a, const TdAnimEnv *env) {
  if (a->kind == TD_ANIM_NONE) return false;
  if (env->motion == TD_MOTION_OFF) return true;
  if (!env->charging && env->battery_pct <= TD_BATT_CRITICAL_PCT) return true;
  return env->obstructed;
}

uint32_t td_anim_due_votes(const TdAnim *a) {
  const TdMagiTimeline *tl = td_magi_timeline(a->kind);
  uint32_t due = 0;
  if (!tl) return 0;
  for (int i = 0; i < TD_CHECK_COUNT; i++) {
    if (a->t_ms >= tl->vote_ms[i] && a->votes[i] == TD_VOTE_PENDING) due |= 1u << i;
  }
  return due;
}

int td_anim_pass_count(const TdAnim *a) {
  int n = 0;
  for (int i = 0; i < TD_CHECK_COUNT; i++) n += a->votes[i] == TD_VOTE_PASS;
  return n;
}

const char *td_decision_name(TdDecision d) {
  switch (d) {
    case TD_DECIDE_START: return "start";
    case TD_DECIDE_SKIP_OFF: return "off";
    case TD_DECIDE_SKIP_BUSY: return "busy";
    case TD_DECIDE_SKIP_COOLDOWN: return "cooldown";
    case TD_DECIDE_SKIP_BATTERY: return "battery";
  }
  return "?";
}

/* ---------- Shake screen ---------- */

int td_fx_duration(int fx) {
  switch (fx) {
    case TD_FX_EMERGENCY_HEX: return TD_FX_HEX_MS;
    case TD_FX_MAGI_VOTE: return TD_FX_MAGI_MS;
    case TD_FX_ENTRY_PLUG: return TD_FX_PLUG_MS;
    case TD_FX_UMBILICAL: return TD_FX_UMBILICAL_MS;
    default: return TD_FX_SYNC_MS;
  }
}

int td_fx_pick(int setting, int last, uint32_t random) {
  if (setting >= 0 && setting < TD_FX_COUNT) return setting;
  if (setting != TD_FX_SHUFFLE) return TD_FX_SYNC_GRAPH;
  if (last < 0 || last >= TD_FX_COUNT) return (int)(random % TD_FX_COUNT);
  int i = (int)(random % (TD_FX_COUNT - 1));
  return i >= last ? i + 1 : i;
}

int td_fx_max_steps(int fx) {
  return (2 * td_fx_duration(fx)) / TD_FRAME_MS + 4;
}

bool td_peek_open(const TdPeek *p) {
  return p->phase != TD_PEEK_IDLE;
}

void td_peek_close(TdPeek *p) {
  p->phase = TD_PEEK_IDLE;
  p->t_ms = 0;
  p->steps = 0;
}

static bool peek_cut(const TdPeekEnv *env) {
  return env->motion == TD_MOTION_OFF || (!env->charging && env->battery_pct <= TD_BATT_LOW_PCT);
}

TdPeekEvent td_peek_dismiss(TdPeek *p, const TdPeekEnv *env) {
  if (p->phase == TD_PEEK_IDLE || p->phase == TD_PEEK_OUT) return TD_PEEK_NOOP;
  if (peek_cut(env)) {
    td_peek_close(p);
    return TD_PEEK_CLOSE;
  }
  int dur = td_fx_duration(p->fx);
  /* Reversing mid-opening continues from the frame on screen. */
  int t = p->phase == TD_PEEK_IN ? dur - p->t_ms : 0;
  p->phase = TD_PEEK_OUT;
  p->t_ms = t < 0 ? 0 : t;
  p->steps = 0;
  return TD_PEEK_CLOSE_FX;
}

int td_peek_frame_ms(const TdPeek *p) {
  if (p->phase != TD_PEEK_OUT) return p->t_ms;
  int t = td_fx_duration(p->fx) - p->t_ms;
  return t < 0 ? 0 : t;
}

TdPeekEvent td_peek_tap(TdPeek *p, const TdPeekEnv *env, int64_t now_ms) {
  if (td_peek_open(p)) {
    int64_t since = now_ms - p->opened_ms;
    /* A clock that moved backwards cannot hold the screen open: treat as elapsed. */
    if (since >= 0 && since < TD_PEEK_DEBOUNCE_MS) return TD_PEEK_NOOP;
    TdPeekEvent ev = td_peek_dismiss(p, env);
    if (ev == TD_PEEK_CLOSE) {
      p->cut_ms = now_ms;
      p->cut_by_tap = true;
    }
    return ev;
  }
  /* A hard cut closes instantly, so the rest of the same shake would reopen the screen. */
  if (p->cut_by_tap) {
    int64_t since = now_ms - p->cut_ms;
    if (since >= 0 && since < TD_PEEK_DEBOUNCE_MS) return TD_PEEK_NOOP;
    p->cut_by_tap = false;
  }
  if (env->shake < TD_SHAKE_WEATHER || env->shake > TD_SHAKE_HERMES) return TD_PEEK_NOOP;
  p->screen = env->shake;
  p->fx = td_fx_pick(env->fx, p->played ? p->fx : -1, env->random);
  p->played = true;
  p->t_ms = 0;
  p->steps = 0;
  p->opened_ms = now_ms;
  if (peek_cut(env)) {
    p->phase = TD_PEEK_HOLD;
    return TD_PEEK_OPEN_CUT;
  }
  p->phase = TD_PEEK_IN;
  return TD_PEEK_OPEN_FX;
}

bool td_peek_step(TdPeek *p, int dt_ms) {
  if (p->phase != TD_PEEK_IN && p->phase != TD_PEEK_OUT) return false;
  if (dt_ms < 0 || dt_ms > TD_MAX_DT_MS) dt_ms = TD_FRAME_MS;
  p->t_ms += dt_ms;
  p->steps++;
  if (p->t_ms >= td_fx_duration(p->fx) || p->steps >= td_fx_max_steps(p->fx)) {
    if (p->phase == TD_PEEK_OUT) td_peek_close(p);
    else p->phase = TD_PEEK_HOLD;
    return false;
  }
  return true;
}
