#include "audio.h"
#include "stemware/ima_adpcm.h"
#include "codec.h"
#include "emmc.h"
#include "disk.h"
#include "leds.h"
#include "pwm.h"
#include "util.h"

#include <zephyr/device.h>
#include <zephyr/drivers/i2s.h>

/* 24-bit SWIDTH, stereo, 48 kHz. Per the nRF52840 PS (I2S → EasyDMA), a memory
 * word at SWIDTH=24Bit holds "one right-aligned 24-bit sample sign extended to
 * 32 bit" — i.e. sample in bits[23:0], NOT bits[31:8]. CONFIG.ALIGN (which
 * Zephyr sets to Left for I2S format) only affects framing on the wire, not the
 * RAM layout. So a 16-bit sample is scaled to full 24-bit scale with << 8.
 * Do not "fix" that shift to << 16 — it would clip everything by 8 bits. */
#define FRAMES_PER_BLOCK 128u
#define CHANNELS         2u
#define BYTES_PER_WORD   4u
#define BLOCK_BYTES      (FRAMES_PER_BLOCK * CHANNELS * BYTES_PER_WORD)
#define NUM_BLOCKS       48u   /* ~128 ms TX runway: absorbs a 23 ms read burst + heavy
                              * main-thread preemption without underrunning the I2S DMA */
#define I2S_TIMEOUT_MS   200u

K_MEM_SLAB_DEFINE_STATIC(s_tx_slab, BLOCK_BYTES, NUM_BLOCKS, 4);

#define FEED_STACK 2048
K_THREAD_STACK_DEFINE(s_feed_stack, FEED_STACK);
static struct k_thread s_feed_thread;

static void (*volatile s_heartbeat_hook)(void);

void audio_set_heartbeat_hook(void (*hook)(void))
{
    s_heartbeat_hook = hook;
}

static void audio_heartbeat(void)
{
    void (*hook)(void) = s_heartbeat_hook;
    if (hook != NULL) hook();
}


static const struct device *s_i2s;
static volatile audio_source_t s_source = AUDIO_SRC_SILENCE;
static volatile bool s_running;
static volatile bool s_shutdown_requested;
static volatile bool s_feed_stopped;
static atomic_t s_storage_busy;

/* ── 440 Hz sine via a 2nd-order resonator (no libm) ─────────────────────── */
/* y[n] = K·y[n-1] − y[n-2] with y[-1]=0, y[0]=A·sin(w) gives y[n] = A·sin(w(n+1)),
 * so TONE_A is the PEAK, not the seed. The old 4.0e7 was 4.8× past 24-bit full
 * scale (±8388607) and wrapped into a buzz — the "y1_init ≈ 2.3e6 fits" note
 * only checked the first sample. 2.0e6 ≈ −12 dBFS: clearly audible as a fault
 * indicator without being painful. */
#define TONE_A   2.0e6f
#define TONE_K   1.9966822f   /* 2·cos(2π·440/48000) */
#define TONE_SW  0.0575539f   /*   sin(2π·440/48000) */
static float s_y1, s_y2;

static void tone_reset(void)
{
	s_y2 = 0.0f;
	s_y1 = TONE_A * TONE_SW;
}

/* ── IMA-ADPCM decoder ─────────────────────────────────────────────────────
 * Channels 0 (L) and 1 (R) of stem 0. State carries across blocks.
 * Disk layout: ch0 = bytes [0..63], ch1 = bytes [64..127], low nibble first.
 */


/* Basic mode's only effect: gate one or more stems while their track
 * buttons are held with function down (see audio.h). Bit s = stem s gated;
 * 0 = none. Fixed-rate chop (no tempo sync available -- same constraint as
 * looping) rather than a musical subdivision: half the cycle on, half off,
 * shared across every gated stem so they chop in sync with each other. */
static volatile uint8_t s_gate_mask;
#define GATE_CYCLE_BLOCKS 47u   /* ~125 ms full cycle -- a typical gate/stutter rate */
void audio_set_gate_mask(uint8_t mask) { s_gate_mask = mask & 0x0Fu; }

/* ── Buffer fill ────────────────────────────────────────────────────────────── */

/* Mix + ADPCM-decode one 512-byte block (4 stereo stems) into 128 stereo frames.
 * Shared by the prefetch path and the in-RAM loop cache so both stay identical. */
static void decode_block(const uint8_t *blk, int32_t *buf)
{
	int32_t bufpeak = 0;
	/* Snapshot once per block (not per sample): which stems, if any, are
	 * gated, and whether this block falls in the "on" or "off" half of the
	 * cycle. */
	uint8_t gate_mask = s_gate_mask;
	bool gate_on = (s_cur_block % GATE_CYCLE_BLOCKS) < (GATE_CYCLE_BLOCKS / 2u);
	for (uint32_t i = 0; i < FRAMES_PER_BLOCK; i++) {
		int32_t l = 0, r = 0;
		/* Mix all 4 stems: each stem = 128 bytes (64 L + 64 R) */
		for (int stem = 0; stem < 4; stem++) {
			uint32_t ol = (uint32_t)stem * 128u + i / 2u;
			uint32_t or_ = (uint32_t)stem * 128u + 64u + i / 2u;
			uint8_t bl  = blk[ol];
			uint8_t br  = blk[or_];
			uint8_t nl  = (i & 1u) ? (bl >> 4) : (bl & 0xFu);
			uint8_t nr  = (i & 1u) ? (br >> 4) : (br & 0xFu);
			/* Decode every stem (advances its ADPCM predictor even when
			 * silenced, so a muted fader never desyncs the decoder), then
			 * scale by the live fader gain (0..256, 256 = unity). */
			int32_t g = s_stem_gain[stem];
			if ((gate_mask & (1u << stem)) && !gate_on) g = 0;
			l += (sw_ima_adpcm_decode_nibble(nl, &s_pred[stem * 2], &s_sidx[stem * 2])     * g) >> 8;
			r += (sw_ima_adpcm_decode_nibble(nr, &s_pred[stem * 2 + 1], &s_sidx[stem * 2 + 1]) * g) >> 8;
		}
		/* Average 4 stems (>>2): sum of four ±32767 values is ±131068,
		 * so >>2 → ±32767 max and NEVER clips. The old >>1 clipped hard
		 * whenever 2+ stems were loud → constant crunch/clicks. Make up
		 * the 6 dB with the speaker volume. Clamp kept as a safety net. */
		l >>= 2;
		r >>= 2;
		if (l >  32767) l =  32767;
		if (l < -32768) l = -32768;
		if (r >  32767) r =  32767;
		if (r < -32768) r = -32768;
		/* Track buffer peak for the LED visualizer. */
		int32_t al = l < 0 ? -l : l;
		int32_t ar = r < 0 ? -r : r;
		if (al > bufpeak) bufpeak = al;
		if (ar > bufpeak) bufpeak = ar;
		/* 16-bit sample → 24-bit right-aligned (bits[23:8]) */
		buf[2 * i]     = (int32_t)(l << 8);
		buf[2 * i + 1] = (int32_t)(r << 8);
	}
	/* Peak-hold for the LED VU. Main reads + resets this every loop and
	 * applies its own time-based decay — so the meter stays smooth even
	 * while the feed thread is busy in a multi-block eMMC read. */
	if (bufpeak > s_peak) s_peak = bufpeak;
}

static void fill_block(int32_t *buf)
{
	if (s_source == AUDIO_SRC_TONE) {
		for (uint32_t i = 0; i < FRAMES_PER_BLOCK; i++) {
			float y = TONE_K * s_y1 - s_y2;
			s_y2 = s_y1;
			s_y1 = y;
			int32_t s = (int32_t)y;
			buf[2 * i]     = s;
			buf[2 * i + 1] = s;
		}
		return;
	}

	if (s_source == AUDIO_SRC_ADPCM && s_playing && s_song_block_count > 0
	    && !emmc_write_multi_active()) {
		/* Consume loop start on the feed thread so the saved ADPCM state and
		 * block position are an atomic, decoder-owned boundary. */
		if (s_loop_start_req) {
			s_loop_start_req = false;
			s_loop_start = s_cur_block < s_song_block_count ? s_cur_block : 0;
			for (int i = 0; i < 8; i++) {
				s_loop_pred[i] = s_pred[i];
				s_loop_sidx[i] = s_sidx[i];
			}
			loop_set_end();
			s_loop_active = s_loop_end > s_loop_start;
			loop_preload();
			s_loop_pf_dirty = false;
		}

		/* Loop stopped (Play released / song changed): drop any stale prefetch
		 * so the normal path re-reads from the current position, and drop the
		 * cache we no longer need. */
		if (s_loop_pf_dirty) {
			s_loop_pf_dirty = false;
			s_loop_cache_ok = false;
			s_lvl_loaded = false;  /* loop cache reused the level RAM */
			s_pf_pos = s_pf_count = 0;
		}

		/* Seamless in-RAM loop: every pass is served from s_loop_buf, never
		 * touching eMMC, so the wrap is an instant pointer reset (no stall). */
		if (s_loop_active && s_loop_cache_ok) {
			decode_block(s_audio_buf.loop + s_loop_pos * 512u, buf);
			if (++s_loop_pos >= s_loop_len) {
				s_loop_pos = 0;
				s_cur_block = s_loop_start;
				for (int i = 0; i < 8; i++) {
					s_pred[i] = s_loop_pred[i];
					s_sidx[i] = s_loop_sidx[i];
				}
			} else {
				s_cur_block++;
			}
			return;
		}

		if (s_loop_active && s_cur_block >= s_loop_end) {
			s_cur_block = s_loop_start;
			s_pf_pos = s_pf_count = 0;
			for (int i = 0; i < 8; i++) {
				s_pred[i] = s_loop_pred[i];
				s_sidx[i] = s_loop_sidx[i];
			}
		} else if (atomic_get(&s_skip_req) != 0 || s_cur_block >= s_song_block_count) {
			const int skip_request = atomic_get(&s_skip_req);
			change_song(skip_request < 0 ? -1 : 1);  /* rocker skip, or natural end */
			atomic_set(&s_skip_req, 0);
			s_cur_block = 0;
			s_pf_pos = s_pf_count = 0;   /* force refill from block 0 */
			for (int i = 0; i < 8; i++) { s_pred[i] = 0; s_sidx[i] = 0; }
			s_loop_active = false;
			s_loop_cache_ok = false;
		}

		/* Refill prefetch buffer when exhausted (batched CMD18 streaming read). */
		if (s_pf_pos >= s_pf_count) {
			uint32_t remaining = (s_cur_block < s_song_block_count)
				? s_song_block_count - s_cur_block : 0;
			uint32_t n = remaining < PREFETCH_BLOCKS ? remaining : PREFETCH_BLOCKS;
			if (n == 0)
				goto tone_fallback;
			uint32_t t0 = k_cycle_get_32();
			bool ok = emmc_read_blocks(s_song_block_start + s_cur_block, s_pf_buf, n);
			uint32_t dt = k_cycle_get_32() - t0;
			/* µs per block = cycles / (cyc_per_us) / n */
			s_last_read_us = k_cyc_to_us_floor32(dt) / (n ? n : 1u);
			if (s_last_read_us > s_max_read_us) s_max_read_us = s_last_read_us;
			if (ok) {
				s_pf_count = n;
				s_pf_pos   = 0;
			} else {
				s_pf_count = s_pf_pos = 0;
				goto tone_fallback;
			}

			/* Load the whole (decimated) level array into RAM once, at the
			 * first refill of the song, while we own the bus. One-time only. */
			if (s_lvl_present && !s_lvl_loaded) {
				if (emmc_read_blocks(s_lvl_start, s_lvl_ram, s_lvl_blocks))
					s_lvl_loaded = true;
			}
		}

		{
			const uint8_t *blk = s_pf_buf + s_pf_pos * 512u;
			s_pf_pos++;
			s_cur_block++;
			decode_block(blk, buf);
			return;
		}
tone_fallback:
		/* Seed the resonator on first use. tone_reset() is otherwise only
		 * reached via audio_set_source(AUDIO_SRC_TONE), which main never calls
		 * — so both state vars sat at 0 and this "audible indicator" emitted
		 * pure silence, making a failed eMMC read look like a quiet passage. */
		if (s_y1 == 0.0f && s_y2 == 0.0f) tone_reset();
		/* eMMC read failed: output tone as audible indicator (vs silence = invisible) */
		for (uint32_t i = 0; i < FRAMES_PER_BLOCK; i++) {
			float y = TONE_K * s_y1 - s_y2;
			s_y2 = s_y1; s_y1 = y;
			int32_t s = (int32_t)y;
			buf[2 * i]     = s;
			buf[2 * i + 1] = s;
		}
		return;
	}

	/* Silence (paused or no song loaded) */
	for (uint32_t i = 0; i < CHANNELS * FRAMES_PER_BLOCK; i++)
		buf[i] = 0;
}

/* ── Feed thread ─────────────────────────────────────────────────────────────── */

static void audio_feed_stop(void)
{
    if (s_i2s != NULL)
        (void)i2s_trigger(s_i2s, I2S_DIR_TX, I2S_TRIGGER_DROP);
    s_running = false;
    s_feed_stopped = true;
}

static void feed_main(void *a, void *b, void *c)
{
	(void)a; (void)b; (void)c;

	/* Prime a deep queue before START so the first (bursty) eMMC refill has
	 * full TX runway. TX queue holds NUM_BLOCKS; fill all but one. Stop early
	 * and graceful if a write can't be queued. */
	int primed = 0;
	for (int i = 0; i < (int)NUM_BLOCKS - 1; i++) {
		if (s_shutdown_requested) { audio_feed_stop(); return; }
		void *blk;
		if (k_mem_slab_alloc(&s_tx_slab, &blk, K_FOREVER) != 0) break;
		fill_block((int32_t *)blk);
		if (s_shutdown_requested) { k_mem_slab_free(&s_tx_slab, blk); audio_feed_stop(); return; }
		if (i2s_write(s_i2s, blk, BLOCK_BYTES) != 0) {
			k_mem_slab_free(&s_tx_slab, blk);
			break;
		}
		primed++;
		audio_heartbeat();
	}
	if (s_shutdown_requested || primed == 0) { audio_feed_stop(); return; }

	if (i2s_trigger(s_i2s, I2S_DIR_TX, I2S_TRIGGER_START) != 0) { audio_feed_stop(); return; }
	s_running = true;

	while (1) {
		if (s_shutdown_requested) { audio_feed_stop(); return; }
		void *blk;

		/* Alloc-timeout = TX underrun (eMMC stall drained the queue) or i2s
		 * error state. Recover and keep going — NEVER exit the thread, or audio
		 * dies for good and play can't restart it. */
		if (k_mem_slab_alloc(&s_tx_slab, &blk, K_MSEC(I2S_TIMEOUT_MS)) != 0) {
			if (s_shutdown_requested) { audio_feed_stop(); return; }
			s_recoveries++;
			i2s_trigger(s_i2s, I2S_DIR_TX, I2S_TRIGGER_DROP);
			/* DROP returns all queued buffers to the slab. Re-prime the FULL
			 * queue (not just 2) before restarting — a shallow re-prime drains
			 * before the next ~20 ms eMMC prefetch read completes and underruns
			 * again, cascading. Full runway lets a transient underrun self-heal. */
			for (int i = 0; i < (int)NUM_BLOCKS - 1; i++) {
				if (s_shutdown_requested) { audio_feed_stop(); return; }
				/* Bounded, NOT K_FOREVER: this assumed DROP always returns every
				 * queued buffer to the slab. If DROP fails (i2s in an error
				 * state) nothing is freed, and a K_FOREVER alloc parks the feed
				 * thread for good — audio dies permanently with no way back,
				 * since only this thread can restart the stream. */
				if (k_mem_slab_alloc(&s_tx_slab, &blk, K_MSEC(I2S_TIMEOUT_MS)) != 0) break;
				fill_block((int32_t *)blk);
				if (i2s_write(s_i2s, blk, BLOCK_BYTES) != 0) {
					k_mem_slab_free(&s_tx_slab, blk);
					break;
				}
				audio_heartbeat();
			}
			i2s_trigger(s_i2s, I2S_DIR_TX, I2S_TRIGGER_START);
			continue;
		}

		fill_block((int32_t *)blk);
		if (i2s_write(s_i2s, blk, BLOCK_BYTES) != 0) {
			s_write_fails++;
			k_mem_slab_free(&s_tx_slab, blk);
			/* DMA not running (no BCLK yet or error). Drop into the recovery
			 * path on the next iteration via a short yield. */
			i2s_trigger(s_i2s, I2S_DIR_TX, I2S_TRIGGER_DROP);
			k_sleep(K_MSEC(2));
		} else {
			s_blocks_fed++;
			audio_heartbeat();
		}
	}
}

/* ── Public API ─────────────────────────────────────────────────────────────── */

bool audio_init(void)
{
	s_shutdown_requested = false;
	s_feed_stopped = false;
	atomic_set(&s_storage_busy, 0);
	atomic_set(&s_skip_req, 0);
	codec_note_audio(0, 1);
	s_i2s = DEVICE_DT_GET(DT_NODELABEL(i2s0));
	if (!device_is_ready(s_i2s)) { codec_note_audio(0, 2); return false; }

	struct i2s_config cfg = {0};
	/* SWIDTH=24 (nRF I2S max; 32 is rejected as EINVAL). Samples are
	 * right-aligned in bits[23:0] of each 32-bit word, MSB(bit23) sent first. */
	cfg.word_size      = 24u;
	cfg.channels       = CHANNELS;
	cfg.format         = I2S_FMT_DATA_FORMAT_I2S;
	cfg.options        = I2S_OPT_BIT_CLK_SLAVE | I2S_OPT_FRAME_CLK_SLAVE;
	cfg.frame_clk_freq = 48000u;
	cfg.mem_slab       = &s_tx_slab;
	cfg.block_size     = BLOCK_BYTES;
	cfg.timeout        = I2S_TIMEOUT_MS;

	int cfg_ret = i2s_configure(s_i2s, I2S_DIR_TX, &cfg);
	codec_note_audio(cfg_ret, 3);
	if (cfg_ret != 0) return false;

	/* Preemptible priority 5 — ABOVE the main thread (lowered to 10) so main's
	 * button/USB/LED work can never starve the feed (that starvation was the old
	 * underrun cause), but BELOW the UI thread (priority 1) so the faders + LED
	 * meters can preempt the feed's long bit-bang eMMC reads and stay real-time.
	 * A cooperative feed could not be preempted at all, which froze the UI for
	 * ~68 ms per read. The feed yields to main whenever its alloc/i2s_write
	 * blocks (TX queue full), which is often, so main still gets WDT/buttons. */
	k_thread_create(&s_feed_thread, s_feed_stack, FEED_STACK,
			feed_main, NULL, NULL, NULL,
			K_PRIO_PREEMPT(5), K_FP_REGS, K_NO_WAIT);
	k_thread_name_set(&s_feed_thread, "i2s_feed");

	k_sleep(K_MSEC(20));
	/* Leave both outputs muted. main() applies the saved volume and jack
	 * routing; unmuting the speaker here caused a boot pop (wrong level, and
	 * the speaker path live even with headphones already plugged in). */

	codec_note_audio_running(s_running);
	codec_note_audio(0, 4);
	return true;
}

bool audio_shutdown(uint32_t timeout_ms)
{
    audio_pause();
    if (s_i2s == NULL || s_feed_stopped) return true;
    s_shutdown_requested = true;
    const int64_t deadline = k_uptime_get() + timeout_ms;
    while (!s_feed_stopped && k_uptime_get() < deadline)
        k_sleep(K_MSEC(1));
    if (s_feed_stopped) return true;
    /* Force DMA to drop queued blocks, but do not claim the feed thread has
     * exited. The caller must not power down eMMC/codec until it really stops. */
    if (s_i2s != NULL)
        (void)i2s_trigger(s_i2s, I2S_DIR_TX, I2S_TRIGGER_DROP);
    s_running = false;
    return false;
}

void audio_set_source(audio_source_t src)
{
	if (src == AUDIO_SRC_TONE) tone_reset();
	s_source = src;
}

bool audio_running(void)
{
	return s_running;
}

void audio_set_playlist(uint16_t song_count, uint16_t current_idx)
{
	s_song_count = song_count;
	s_cur_song   = current_idx;
}

void audio_load_song(uint32_t block_start, uint32_t block_count)
{
	s_playing          = false;
	s_loop_active      = false;
	s_loop_start_req   = false;
	s_loop_cache_ok    = false;
	s_loop_pf_dirty    = false;
	s_song_block_start = block_start;
	s_song_block_count = block_count;
	s_cur_block        = 0;
	s_pf_pos = s_pf_count = 0;
	for (int i = 0; i < 8; i++) { s_pred[i] = 0; s_sidx[i] = 0; }
	lvl_setup(block_start, block_count);
}

void audio_set_levels_enabled(bool enabled) { s_lvl_enabled = enabled; }

void audio_play(void)  { if (atomic_get(&s_storage_busy) == 0 && !s_shutdown_requested) { s_playing = true; if (atomic_get(&s_storage_busy) != 0) s_playing = false; } }
void audio_pause(void) { s_playing = false; }
void audio_skip(int dir) { if (atomic_get(&s_storage_busy) == 0) { atomic_set(&s_skip_req, (dir < 0) ? -1 : 1); if (atomic_get(&s_storage_busy) != 0) atomic_set(&s_skip_req, 0); } }

void audio_set_storage_busy(bool busy)
{
    const bool was_busy = atomic_get(&s_storage_busy) != 0;
    atomic_set(&s_storage_busy, busy ? 1 : 0);
    if (busy && !was_busy) {
        audio_pause();
        audio_loop_stop();
        atomic_set(&s_skip_req, 0);
    }
}

void audio_loop_start(void)
{
	if (atomic_get(&s_storage_busy) != 0 || s_song_block_count == 0) return;
	s_loop_start_req = true;
	if (atomic_get(&s_storage_busy) != 0) s_loop_start_req = false;
}

void audio_loop_stop(void)
{
	s_loop_start_req = false;
	s_loop_active    = false;
	s_loop_pf_dirty  = true;
}

void audio_loop_change_divider(int direction)
{
	if (atomic_get(&s_storage_busy) != 0) return;
	int next = (int)s_loop_div_idx + (direction < 0 ? -1 : 1);
	if (next < 0) next = 0;
	if (next >= (int)LOOP_DIV_COUNT) next = (int)LOOP_DIV_COUNT - 1;
	s_loop_div_idx = (uint8_t)next;
	/* Re-anchor and reload the cache at the new length so the wrap stays
	 * in-RAM and seamless; resolves like the rocker on the feed thread. */
	if (s_loop_active) s_loop_start_req = true;
	if (atomic_get(&s_storage_busy) != 0) s_loop_start_req = false;
}

void audio_loop_move(int direction)
{
	if (atomic_get(&s_storage_busy) != 0) return;
	(void)direction;
	/* Re-anchor at a decoded block boundary; this is safe for the ADPCM state
	 * and gives the rocker a responsive momentary loop gesture. */
	if (s_loop_active) audio_loop_start();
}

bool audio_loop_active(void) { return s_loop_active; }
uint8_t audio_loop_div_idx(void) { return s_loop_div_idx; }
uint8_t audio_loop_div_count(void) { return LOOP_DIV_COUNT; }

/* Index of stem `stem` in the baked level array at block `blk`, or UINT32_MAX
 * if there is no valid baked level. The caller passes a smooth real-time block
 * estimate (not s_cur_block, which freezes during eMMC reads → choppy meters). */
static uint32_t lvl_index_at(uint32_t blk, int stem)
{
	/* Loop cache reuses the same RAM as the baked-level array. Reading it
	 * while the cache is live (or after a loop until levels are reloaded)
	 * would treat ADPCM bytes as VU peaks. */
	if (!s_lvl_present || !s_lvl_loaded || s_lvl_count < LVL_STEMS || s_loop_cache_ok)
		return 0xFFFFFFFFu;
	uint32_t idx = (blk / LVL_DECIM) * LVL_STEMS + (uint32_t)stem;
	uint32_t last = s_lvl_count - LVL_STEMS + (uint32_t)stem;
	if (idx > last) idx = last;
	return idx;
}

/* Baked level (0..255) of one stem at block `blk`, scaled by its live fader gain
 * so a muted/faded stem dims. For the per-stem track LEDs. */
uint32_t audio_stem_level_at(uint32_t blk, int stem)
{
	if (stem < 0 || stem > 3) return 0;
	uint32_t idx = lvl_index_at(blk, stem);
	if (idx == 0xFFFFFFFFu) return 0;
	uint32_t v = s_lvl_ram[idx];
	return (v * s_stem_gain[stem]) >> 8;   /* 0..255 */
}

/* Overall VU level (0..255) for the pb-LED meter at block `blk`: the four stems
 * summed, each scaled by its fader gain, so the meter tracks the live mix.
 * Falls back to the on-device peak-hold for discs without baked levels. */
uint32_t audio_vu_level_at(uint32_t blk)
{
	if (s_lvl_present && s_lvl_loaded && s_lvl_count >= LVL_STEMS && !s_loop_cache_ok) {
		uint32_t sum = 0;
		for (int s = 0; s < 4; s++) sum += audio_stem_level_at(blk, s);   /* 0..1020 */
		sum >>= 2;                                                        /* 0..255  */
		return sum > 255 ? 255 : sum;
	}
	/* fallback: on-device peak-hold (0..32767), scaled to 0..255.
	 * Also used while the loop cache owns the level RAM. */
	int32_t v = s_peak;
	s_peak = 0;
	v >>= 7;
	return (uint32_t)(v > 255 ? 255 : v);
}

void audio_toggle(void) { if (atomic_get(&s_storage_busy) == 0) { s_playing = !s_playing; if (atomic_get(&s_storage_busy) != 0) s_playing = false; } }

uint32_t audio_cur_block(void) { return s_cur_block; }

uint32_t audio_last_read_us(void) { return s_last_read_us; }

static volatile uint16_t s_dbg_ain0;
static volatile uint16_t s_dbg_ain1;
void audio_dbg_set_ain0(uint16_t v) { s_dbg_ain0 = v; }
void audio_dbg_set_ain1(uint16_t v) { s_dbg_ain1 = v; }

void audio_get_diag(audio_diag_t *d)
{
	if (!d) return;
	d->recoveries  = s_recoveries;
	d->write_fails = s_write_fails;
	d->max_read_us = s_max_read_us;
	d->last_read_us = s_last_read_us;
	d->cur_block   = s_cur_block;
	d->blocks_fed  = s_blocks_fed;
	d->crc_errors  = emmc_crc_errors();
	d->ain0        = s_dbg_ain0;
	d->ain1        = s_dbg_ain1;
}

bool audio_is_playing(void) { return s_playing; }
