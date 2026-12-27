#pragma once
/* Terminal Dogma: pure decision logic shared by the watchface and the host tests.
 * No pebble.h here. Times are UTC epoch seconds (int64_t), durations in ms. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---------- Settings ---------- */
enum { TD_CLOCK_SYSTEM, TD_CLOCK_24H, TD_CLOCK_12H };
enum { TD_LAYOUT_STEPS_WEATHER, TD_LAYOUT_BATTERY_WEATHER, TD_LAYOUT_STEPS_BATTERY };
enum { TD_ACCENT_RED, TD_ACCENT_AMBER, TD_ACCENT_GREEN, TD_ACCENT_CYAN };
enum { TD_TEMP_C, TD_TEMP_F };
enum { TD_SYNC_FRESHNESS, TD_SYNC_STEPS, TD_SYNC_BATTERY, TD_SYNC_AESTHETIC, TD_SYNC_PACE };
enum { TD_MOTION_OFF, TD_MOTION_SUBTLE, TD_MOTION_FULL };
enum { TD_SHAKE_OFF, TD_SHAKE_WEATHER, TD_SHAKE_HEART, TD_SHAKE_STEPS, TD_SHAKE_HERMES };
/* TD_FX_SHUFFLE is a setting value only: each opening picks one of the others. */
enum { TD_FX_SYNC_GRAPH, TD_FX_EMERGENCY_HEX, TD_FX_MAGI_VOTE, TD_FX_ENTRY_PLUG, TD_FX_UMBILICAL, TD_FX_SHUFFLE };
#define TD_FX_COUNT TD_FX_SHUFFLE /* transitions that can actually play */
enum { TD_VIBE_OFF, TD_VIBE_ON };
enum { TD_HERMES_OFF, TD_HERMES_ON };

typedef enum {
  TD_SET_CLOCK, TD_SET_LAYOUT, TD_SET_ACCENT, TD_SET_TEMP_UNIT, TD_SET_SYNC, TD_SET_MOTION,
  TD_SET_SHAKE, TD_SET_SHAKE_FX, TD_SET_LINK_VIBE, TD_SET_TZ2, TD_SET_HERMES, TD_SET_LOOK,
  TD_SETTING_COUNT
} TdSettingId;

/* Schema 1: releases up to 1.0.16 (first five settings). Schema 2: adds TD_SET_MOTION.
 * Schema 3: adds TD_SET_SHAKE and TD_SET_SHAKE_FX. Schema 4: defaults shake to heart rate.
 * Schema 5: adds TD_SET_LINK_VIBE and TD_SET_TZ2, both off by default (nothing to migrate).
 * Schema 6: adds TD_SET_HERMES, off by default (nothing to migrate).
 * Schema 7: adds optional look detection. */
#define TD_SETTINGS_SCHEMA 7
enum { TD_LOOK_OFF, TD_LOOK_LIGHT, TD_LOOK_MAGI };

typedef struct { int v[TD_SETTING_COUNT]; } TdSettings;

void td_settings_defaults(TdSettings *s);
int td_setting_default(int id);
int td_setting_clamp(int id, int value);
/* Loads stored values (stored[i] valid when bit i of present_mask is set), clamps them,
 * and applies explicit migrations from stored_schema (0 = nothing stored yet).
 * Returns the mask of settings that must be written now to pin migrated defaults. */
uint32_t td_settings_load(TdSettings *s, const int *stored, uint32_t present_mask, int stored_schema);
/* Mask of settings whose value differs between the two structs (what to persist). */
uint32_t td_settings_diff(const TdSettings *a, const TdSettings *b);

/* ---------- Weather ---------- */
#define TD_WEATHER_REFRESH_S (30 * 60)   /* ask the phone for new data after this age */
#define TD_WEATHER_STALE_S (60 * 60)     /* show as STALE (grey) from this age */
#define TD_WEATHER_EXPIRE_S (6 * 60 * 60) /* show as unavailable (--) from this age */
#define TD_WEATHER_SKEW_S (5 * 60)       /* tolerated phone/watch clock skew */
#define TD_SYNC_DRAIN_S (30 * 60)        /* SYNC freshness rail drains over this age */

typedef enum { TD_WX_NONE, TD_WX_FRESH, TD_WX_STALE } TdWeatherState;

TdWeatherState td_weather_state(bool have, int64_t ts, int64_t now);
int td_sync_freshness_pct(bool have, int64_t ts, int64_t now);
/* Observation time to store for a received temperature. A phone-supplied time is
 * clamped so it is never in the future and never older than the expiry age. */
int64_t td_weather_accept_ts(bool has_msg_ts, int64_t msg_ts, int64_t now);
/* Edge trigger for the MAGI response: only missing/stale -> fresh counts, never fresh -> fresh. */
bool td_weather_is_recovery(TdWeatherState before, TdWeatherState after);

typedef struct {
  int64_t last_attempt; /* when the last REQUEST_WEATHER went out */
  int attempts;         /* consecutive requests without a weather reply */
} TdWeatherSched;

int td_weather_backoff_s(int attempts);
bool td_weather_should_request(const TdWeatherSched *s, bool connected, bool have, int64_t ts,
                               int64_t now);
void td_weather_note_attempt(TdWeatherSched *s, int64_t now);
void td_weather_note_success(TdWeatherSched *s);
void td_weather_note_reconnect(TdWeatherSched *s);

/* ---------- Hourly forecast ---------- */
#define TD_FC_SLOTS 12 /* hours stored, starting at the hour of the fetch */
#define TD_FC_SHOWN 6  /* hours shown on the shake screen */
#define TD_FC_RAIN_PCT 50 /* first hour at or above this chance is called out */

typedef struct {
  int32_t start;               /* UTC start of slot 0; 0 = no forecast */
  int32_t ts;                  /* when it was fetched (same freshness rules as weather) */
  uint8_t count;               /* valid slots */
  int8_t temp_c[TD_FC_SLOTS];
  uint8_t rain_pct[TD_FC_SLOTS];
  uint8_t code[TD_FC_SLOTS];   /* WMO weather code */
} TdForecast;

/* Index of the slot containing `now`, or -1 when the forecast is missing, expired
 * or entirely in the past. Hours already gone are never shown. */
int td_forecast_first(const TdForecast *f, int64_t now);
/* Slots shown from `first` (at most TD_FC_SHOWN). */
int td_forecast_shown(const TdForecast *f, int first);
/* Offset (0-based, from `first`) of the first shown hour with rain >= TD_FC_RAIN_PCT, or -1. */
int td_forecast_rain_at(const TdForecast *f, int first);
/* Short label for a WMO weather code: CLEAR, CLOUD, FOG, RAIN, SNOW, STORM or "--". */
const char *td_wmo_label(int code);
/* Temperature in the display unit (no suffix). */
int td_temp_in_unit(int temp_c, int unit);

/* ---------- Heart-rate history ---------- */
#define TD_HR_BUCKETS 18      /* 10-minute averages over the last 3 hours */
#define TD_HR_BUCKET_S (10 * 60)
#define TD_STEP_HOURS 24     /* hourly step buckets since midnight, for the steps screen */

typedef struct { int count, min, max, avg; } TdHrStats;
/* Statistics over buckets with a reading (value > 0). count is 0 when there are none. */
TdHrStats td_hr_stats(const int16_t *bpm, int n);
/* Running sums for building the buckets from the watch's per-minute history. */
typedef struct { int32_t sum[TD_HR_BUCKETS]; int16_t n[TD_HR_BUCKETS]; } TdHrAccum;
/* Adds one minute record that starts at minute_utc to the bucket it falls in, for a 3-hour
 * window starting at window_start. Ignored when invalid, when bpm is 0 or 255 (the firmware
 * pads missing minutes with 0xFF), or when the minute is outside the window. */
void td_hr_accum_add(TdHrAccum *acc, int64_t window_start, int64_t minute_utc, int bpm, bool invalid);
/* Writes each bucket's rounded average into bpm (0 for a bucket with no minutes). */
void td_hr_accum_finish(const TdHrAccum *acc, int16_t *bpm);
/* Maps v in [lo, hi] onto [y_bottom, y_top] (screen y grows downwards), with a 10% margin. */
int td_scale_y(int v, int lo, int hi, int y_top, int y_bottom);

/* ---------- Steps pace ----------
 * Today's steps against the firmware's average for this kind of day (weekday or weekend). */
typedef struct {
  bool valid;          /* today and both averages are available and typical_day > 0 */
  int32_t today;       /* steps since midnight */
  int32_t typical_now; /* average steps by this time of day */
  int32_t typical_day; /* average steps over the whole day */
} TdPace;

/* SYNC rail fill: today against the typical whole day, 0..100; 0 when not valid. */
int td_pace_fill_pct(const TdPace *p);
/* Where the typical-by-now marker sits on the rail, 0..100; -1 when not valid. */
int td_pace_marker_pct(const TdPace *p);
/* "680 BEHIND", "1,200 AHEAD", "ON PACE" (within 1%), or "--" when not valid. */
void td_format_pace(char *buf, size_t n, const TdPace *p);

/* ---------- Second time zone ---------- */
#define TD_TZ2_CITY_COUNT 18 /* index 0 is Off */
/* Three-letter code for a city index, or "" for Off and out-of-range values. */
const char *td_tz2_label(int index);
/* "TYO 04:05" in 24 h mode, "TYO 4:05AM" in 12 h mode. offset_min is the zone's
 * current UTC offset in minutes (the phone supplies it, DST included). */
void td_format_tz2(char *buf, size_t n, int index, int64_t utc_now, int offset_min, bool use_24h);
bool td_tz2_offset_valid(int offset_min);
/* TZ2_OFFSET value from the phone meaning "cannot be computed" (outside the valid range). */
#define TD_TZ2_OFFSET_UNAVAILABLE 9999
typedef enum { TD_TZ2_KEEP, TD_TZ2_SET, TD_TZ2_CLEAR } TdTz2Action;
/* What to do with the stored offset for an incoming message: city_changed is whether it changed
 * TZ2, has_offset whether it carried TZ2_OFFSET. A valid offset is stored; an unavailable or
 * invalid one, or a city change with no offset, clears it; otherwise it is left alone. */
TdTz2Action td_tz2_apply(bool city_changed, bool has_offset, int offset_min);

/* ---------- Sunrise and sunset ---------- */
/* The next of the two events still in the future: returns its time and sets *is_sunset,
 * or returns 0 when both have passed or are unknown (0). */
int64_t td_sun_next(int64_t sunrise, int64_t sunset, int64_t now, bool *is_sunset);

/* ---------- Hermes (optional, via the Hermes for Index phone plugin) ----------
 * The phone reads the plugin's hermes/watch and hermes/approvals sources and sends a summary.
 * Nothing here is used unless TD_SET_HERMES is on. */
#define TD_HERMES_STALE_S (10 * 60)       /* the plugin refreshes every 1-2 min; older reads hide */
#define TD_HERMES_APPROVAL_TTL_S (5 * 60) /* Hermes' default approval timeout */
#define TD_HERMES_REPLY_LEN 104           /* bytes, NUL included (the plugin sends <= 100 chars) */
#define TD_HERMES_CMD_LEN 72
#define TD_HERMES_CHAT_LEN 28

typedef enum { TD_HSTATE_UNKNOWN, TD_HSTATE_IDLE, TD_HSTATE_WORKING, TD_HSTATE_WAITING } TdHermesState;
/* Why there is no data, from the phone: 0 fine, else the plugin's error. */
typedef enum { TD_HSTATUS_OK, TD_HSTATUS_NO_PLUGIN, TD_HSTATUS_PERMISSION, TD_HSTATUS_SIGN_IN,
               TD_HSTATUS_ERROR } TdHermesStatus;

typedef struct {
  int64_t received;       /* phone time of the read; 0 = nothing received */
  int state;              /* TdHermesState */
  int status;             /* TdHermesStatus */
  int unread;             /* -1 when the plugin did not say */
  int64_t approval_at;    /* when the oldest pending approval was asked; 0 = unknown */
  int approvals;          /* pending approvals */
  char reply[TD_HERMES_REPLY_LEN];
  char approval[TD_HERMES_CMD_LEN];
  char approval_chat[TD_HERMES_CHAT_LEN];
} TdHermes;

/* A read is usable for TD_HERMES_STALE_S (a little clock skew into the future is tolerated). */
bool td_hermes_fresh(const TdHermes *h, int64_t now);
/* There is a pending approval that has not yet timed out. Without an asked time, the
 * approval is assumed to be as old as the read. */
bool td_hermes_approval_live(const TdHermes *h, int64_t now);
/* What the corner tag should say: the label, or NULL for the normal MAGI tag. */
typedef enum { TD_HTAG_NONE, TD_HTAG_WORKING, TD_HTAG_UNREAD, TD_HTAG_WAITING } TdHermesTag;
TdHermesTag td_hermes_tag(const TdHermes *h, int64_t now, char *buf, size_t n);
/* The status-line text for an unread reply: false when there is nothing to show. The reply
 * is upper-cased, its whitespace collapsed, and cut to fit max_chars after the prefix. */
bool td_hermes_ticker(const TdHermes *h, int64_t now, char *buf, size_t n, int max_chars);
/* "NOW", "4M AGO", "2H AGO" for an age in seconds (negative ages read NOW). */
void td_format_age(char *buf, size_t n, int64_t age_s);
/* Copies at most n-1 bytes of src without cutting a UTF-8 sequence in half. */
void td_copy_utf8(char *dst, size_t n, const char *src);

/* ---------- Tiny HUD font ---------- */
/* Row bits (3 wide, MSB left) of the 3x5 HUD font; lower case maps to upper case.
 * td_glyph_known is false for characters the font has no glyph for (drawn blank). */
uint8_t td_glyph_row(char c, int row);
bool td_glyph_known(char c);

/* ---------- Health, power, clock, link ---------- */
typedef struct { bool valid; int32_t value; } TdReading;

void td_format_steps(char *buf, size_t n, TdReading steps);
void td_format_hr(char *buf, size_t n, TdReading hr);
int td_steps_pct(TdReading steps, int goal);
void td_format_weather(char *buf, size_t n, TdWeatherState st, int temp_c, int unit);

#define TD_BATT_LOW_PCT 20
#define TD_BATT_CRITICAL_PCT 10
typedef enum { TD_BATT_NORMAL, TD_BATT_LOW, TD_BATT_CRITICAL, TD_BATT_CHARGING, TD_BATT_PLUGGED } TdBattState;

TdBattState td_battery_state(int pct, bool charging, bool plugged);
void td_format_power(char *buf, size_t n, int pct, TdBattState st);

/* time_buf gets "H:MM"/"HH:MM"; meridiem gets "AM"/"PM", or "" in 24 h mode. */
void td_format_time(char *time_buf, size_t n, char meridiem[3], int hour, int min, bool use_24h);

#define TD_LINK_MEANINGFUL_OUTAGE_S 60
/* alert_done: the disconnect alert has already been decided (buzzed, or skipped for Quiet
 * Time) for the current outage, so it is not decided again. Cleared when a new outage starts. */
typedef struct { bool connected; int64_t lost_at; bool alert_done; } TdLink;
/* Returns true only on a disconnected -> connected edge after an outage of at
 * least TD_LINK_MEANINGFUL_OUTAGE_S. Brief flaps are ignored. */
bool td_link_update(TdLink *l, bool connected, int64_t now);
#define TD_LINK_ALERT_DELAY_S 10 /* buzz only if the link is still down after this */
#define TD_LINK_ALERT_SHOW_S 60  /* the LINK LOST plate shows this long after the loss */
/* A launch while still offline treats an outage buzzed within this long as the same outage. */
#define TD_LINK_ALERT_MEMORY_S (6 * 60 * 60)
/* True while the inverted LINK LOST plate should show: link down for less than
 * TD_LINK_ALERT_SHOW_S. The buzz itself is decided by td_link_should_buzz. */
bool td_link_alert_showing(const TdLink *l, int64_t now);
/* The delayed disconnect buzz: on when the setting is on, the link is still down, Quiet Time
 * is off and this outage has not been decided already. */
bool td_link_should_buzz(const TdLink *l, int vibe_setting, bool quiet_time);
/* Seconds until the alert decision is due for the current outage (never less than 1), or -1
 * when nothing should be armed: setting off, link up, or outage already decided. Covers a
 * launch while offline and the setting being turned on mid-outage. */
int td_link_alert_delay_s(const TdLink *l, int vibe_setting, int64_t now);
/* Mark the current outage as decided (call when the timer fires, buzz or not). */
void td_link_alert_done(TdLink *l);
/* On a launch while offline: if lost_at_marker (persisted when an earlier launch decided the
 * alert) is a plausible earlier time within TD_LINK_ALERT_MEMORY_S, adopt it as this outage's
 * start and mark it decided. Returns true when it did. */
bool td_link_resume(TdLink *l, int64_t lost_at_marker, int64_t now);

/* ---------- MAGI checks ---------- */
typedef enum { TD_VOTE_PENDING, TD_VOTE_PASS, TD_VOTE_LOW, TD_VOTE_LOST, TD_VOTE_OLD, TD_VOTE_NONE } TdVote;
enum { TD_CHECK_PWR, TD_CHECK_LINK, TD_CHECK_DATA, TD_CHECK_COUNT };

TdVote td_vote_power(int pct, bool charging);
TdVote td_vote_link(bool connected);
TdVote td_vote_data(TdWeatherState st);
const char *td_vote_label(TdVote v);

/* ---------- Transition state machine ---------- */
#define TD_FRAME_MS 66                /* nominal step; ~15 fps */
#define TD_FULL_COOLDOWN_S (30 * 60)  /* launch sequence at most once per 30 min (persisted) */
#define TD_RECOVERY_COOLDOWN_S (5 * 60)
#define TD_MAX_DT_MS 250              /* larger or negative clock deltas count as one frame */

typedef enum { TD_ANIM_NONE, TD_ANIM_BOOT, TD_ANIM_MAGI } TdAnimKind;
typedef enum { TD_TRIG_LAUNCH, TD_TRIG_LINK_RESTORED, TD_TRIG_DATA_RECOVERED } TdTrigger;
typedef enum {
  TD_DECIDE_START, TD_DECIDE_SKIP_OFF, TD_DECIDE_SKIP_BUSY, TD_DECIDE_SKIP_COOLDOWN,
  TD_DECIDE_SKIP_BATTERY
} TdDecision;

typedef struct {
  int open_start, open_end;      /* triad opens */
  int vote_ms[TD_CHECK_COUNT];   /* when each check resolves */
  int close_start, close_end;    /* triad closes */
  int duration;                  /* logo restored, sequence over */
} TdMagiTimeline;

typedef struct {
  TdAnimKind kind;
  int t_ms;
  int steps;
  TdVote votes[TD_CHECK_COUNT];
  int64_t last_full_s; /* persisted: when a launch sequence last started */
  int64_t last_any_s;  /* when any sequence last started */
} TdAnim;

typedef struct {
  int motion;
  int battery_pct;
  bool charging;
  bool obstructed;
} TdAnimEnv;

void td_anim_init(TdAnim *a, int64_t persisted_last_full_s);
/* Decides whether a trigger starts a sequence and which one. On TD_DECIDE_START with
 * a launch trigger, *persist_full is set and the caller stores a->last_full_s. */
TdDecision td_anim_trigger(TdAnim *a, TdTrigger trig, const TdAnimEnv *env, int64_t now,
                           bool *persist_full);
/* Advances by dt_ms (guarded). Returns true while the caller should schedule another step. */
bool td_anim_step(TdAnim *a, int dt_ms);
void td_anim_cancel(TdAnim *a);
/* True when a running sequence must stop now because the environment changed:
 * animations turned Off, battery fell to critical while unplugged, or Quick View
 * appeared during the launch sequence (the MAGI-only response stays in the logo area). */
bool td_anim_should_abort(const TdAnim *a, const TdAnimEnv *env);
const TdMagiTimeline *td_magi_timeline(TdAnimKind kind);
int td_anim_max_steps(TdAnimKind kind);
/* Checks that resolved by now and are still pending; caller fills votes[] for these. */
uint32_t td_anim_due_votes(const TdAnim *a);
int td_anim_pass_count(const TdAnim *a);
const char *td_decision_name(TdDecision d);

/* ---------- Shake screen ----------
 * A wrist shake opens the chosen screen through the chosen transition (or a shuffled one),
 * holds it, then plays the same transition in reverse back to the face.
 * A second shake starts that return early. */
#define TD_PEEK_HOLD_MS 10000   /* screen returns to the face after this */
#define TD_PEEK_DEBOUNCE_MS 1500 /* one shake fires several taps; ignore them this long */
#define TD_FX_SYNC_MS 1650
#define TD_FX_HEX_MS 1450
#define TD_FX_MAGI_MS 1600
#define TD_FX_PLUG_MS 1600
#define TD_FX_UMBILICAL_MS 1500

typedef enum { TD_PEEK_IDLE, TD_PEEK_IN, TD_PEEK_HOLD, TD_PEEK_OUT } TdPeekPhase;
typedef enum {
  TD_PEEK_NOOP, TD_PEEK_OPEN_FX, TD_PEEK_OPEN_CUT, TD_PEEK_CLOSE, TD_PEEK_CLOSE_FX
} TdPeekEvent;

typedef struct {
  TdPeekPhase phase;
  int screen;          /* TD_SHAKE_WEATHER .. TD_SHAKE_HERMES while open */
  int fx;              /* TD_FX_* while in TD_PEEK_IN or TD_PEEK_OUT */
  int t_ms;            /* transition clock; TD_PEEK_OUT draws the IN frame at duration - t_ms */
  int steps;
  int64_t opened_ms;   /* wall clock at opening, for the debounce */
  int64_t cut_ms;      /* wall clock of a shake that closed it with a hard cut */
  bool cut_by_tap;     /* cut_ms is set: the rest of that shake must not reopen it */
  bool played;         /* fx holds the previous opening's transition (for shuffle) */
} TdPeek;

typedef struct {
  int shake;           /* TD_SET_SHAKE */
  int fx;              /* TD_SET_SHAKE_FX, TD_FX_SHUFFLE included */
  uint32_t random;     /* any random value; used only by TD_FX_SHUFFLE */
  int motion;          /* TD_SET_MOTION: Off means a hard cut */
  int battery_pct;
  bool charging;
} TdPeekEnv;

/* A tap arrived at wall-clock now_ms. Opens (with or without the transition) or starts the
 * return. Taps during the debounce, while already returning, or within the debounce of a
 * shake that closed the screen with a hard cut are ignored. */
TdPeekEvent td_peek_tap(TdPeek *p, const TdPeekEnv *env, int64_t now_ms);
/* Starts the return to the face: TD_PEEK_CLOSE_FX plays the transition in reverse (from the
 * current frame when the opening is still playing); TD_PEEK_CLOSE is a hard cut, used with
 * animations Off or a low battery. TD_PEEK_NOOP when idle or already returning. */
TdPeekEvent td_peek_dismiss(TdPeek *p, const TdPeekEnv *env);
/* Advances the transition by dt_ms (guarded like td_anim_step). Returns true while
 * another frame is needed; on false the screen is in TD_PEEK_HOLD after opening, or
 * TD_PEEK_IDLE after returning. */
bool td_peek_step(TdPeek *p, int dt_ms);
/* The opening frame to draw: t_ms while opening, the mirrored time while returning. */
int td_peek_frame_ms(const TdPeek *p);
void td_peek_close(TdPeek *p);
int td_fx_duration(int fx);
/* The transition an opening plays: the setting itself, or for TD_FX_SHUFFLE a random one
 * that is never the same as `last` (the previous opening's) twice in a row. */
int td_fx_pick(int setting, int last, uint32_t random);
int td_fx_max_steps(int fx);
bool td_peek_open(const TdPeek *p);
