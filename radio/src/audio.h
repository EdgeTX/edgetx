/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

#include <stddef.h>
#include <string.h>

#include "ff.h"
#include "edgetx_types.h"
#include "dataconstants.h"

#include "hal/audio_driver.h"

#if defined(RTIF_ROLE_RT)
#include "rtif/rt/rtif_rt_audio.h"
#else
/*
  Implements a bit field, number of bits is set by the template,
  each bit can be modified and read by the provided methods.
*/
template <unsigned int NUM_BITS> class BitField
{
  private:
    uint8_t bits[(NUM_BITS + 7) / 8];
  public:
    BitField()
    {
      reset();
    }

    void reset()
    {
      memset(bits, 0, sizeof(bits));
    }

    void setBit(unsigned int bitNo)
    {
      if (bitNo >= NUM_BITS) return;
      bits[bitNo >> 3] = bits[bitNo >> 3] | (1 << (bitNo & 0x07));
    }

    bool getBit(unsigned int bitNo) const
    {
      if (bitNo >= NUM_BITS) return false;
      return bits[bitNo >> 3] & (1 << (bitNo & 0x07));
    }

    unsigned int getSize() const
    {
      return NUM_BITS;
    }
};

#define INDEX_LOGICAL_SWITCH_AUDIO_FILE(index, event) (2*(index)+(event))
#define INDEX_PHASE_AUDIO_FILE(index, event)          (2*(index)+(event))

// max length (example: /SOUNDS/fr/123456789012/1234567890-off.wav)
constexpr uint8_t AUDIO_MODEL_FILENAME_MAXLEN = (sizeof("/SOUNDS/fr/") - 1) + LEN_MODEL_NAME + 1 + LEN_FLIGHT_MODE_NAME + (sizeof("-off.wav") - 1);
constexpr uint8_t AUDIO_LUA_FILENAME_MAXLEN = 42; // Some scripts use long audio paths, even on 128x64 boards
constexpr uint8_t AUDIO_FILENAME_MAXLEN = (AUDIO_LUA_FILENAME_MAXLEN > AUDIO_MODEL_FILENAME_MAXLEN ? AUDIO_LUA_FILENAME_MAXLEN : AUDIO_MODEL_FILENAME_MAXLEN);

#define AUDIO_QUEUE_LENGTH             (16) // must be a power of 2!

#define AUDIO_BUFFER_DURATION          (10)
#define AUDIO_BUFFER_SIZE              (AUDIO_SAMPLE_RATE*AUDIO_BUFFER_DURATION/1000)

#if !defined(AUDIO_SAMPLE_FMT)
  #if defined(SIMU) || defined(AUDIO_SPI)
    #define AUDIO_SAMPLE_FMT AUDIO_SAMPLE_FMT_S16
  #else
    #define AUDIO_SAMPLE_FMT AUDIO_SAMPLE_FMT_U16
  #endif
#endif

#if defined(SIMU)
  #define AUDIO_BUFFER_COUNT           (10) // simulator needs more buffers for smooth audio
#elif defined(AUDIO_SPI)
  #define AUDIO_BUFFER_COUNT           (2)  // smaller than Taranis since there is also a buffer on the ADC chip
#elif defined(STORAGE_USE_SPI_FLASH)
  #define AUDIO_BUFFER_COUNT           (10) // SPI Flash need more buffer for smooth audio
#else
  #define AUDIO_BUFFER_COUNT           (3)
#endif

static_assert((AUDIO_QUEUE_LENGTH & (AUDIO_QUEUE_LENGTH - 1)) == 0,
              "AUDIO_QUEUE_LENGTH must be a power of 2");
static_assert(2 * AUDIO_BUFFER_COUNT <= 255,
              "AUDIO_BUFFER_COUNT free-running counter must fit in uint8_t");
#endif // !RTIF_ROLE_RT

#define BEEP_MIN_FREQ                  (150)
#define BEEP_MAX_FREQ                  (15000)
#define BEEP_DEFAULT_FREQ              (2250)

#define USE_SETTINGS_VOLUME            (127)

#if !defined(RTIF_ROLE_RT)
#if AUDIO_SAMPLE_FMT == AUDIO_SAMPLE_FMT_S16
  typedef int16_t audio_data_t;
  #define AUDIO_DATA_SILENCE 0
#elif AUDIO_SAMPLE_FMT == AUDIO_SAMPLE_FMT_U16
  typedef uint16_t audio_data_t;
  #define AUDIO_DATA_SILENCE 0x8000 
#else
  #error "Unknown audio sample format"
#endif

struct AudioBuffer {
  audio_data_t data[AUDIO_BUFFER_SIZE];
  uint16_t size;
};

extern AudioBuffer audioBuffers[AUDIO_BUFFER_COUNT];

enum FragmentTypes {
  FRAGMENT_EMPTY,
  FRAGMENT_TONE,
  FRAGMENT_FILE,
};

struct Tone {
  uint16_t freq;
  uint16_t duration;
  uint16_t pause;
  int8_t   freqIncr;
  uint8_t  reset;
  uint8_t  pure;    // use the distortion-free sine LUT (e.g. CLI "beep")
  Tone() {};
  Tone(uint16_t freq, uint16_t duration, uint16_t pause, int8_t freqIncr, bool reset, bool pure):
    freq(freq),
    duration(duration),
    pause(pause),
    freqIncr(freqIncr),
    reset(reset),
    pure(pure)
  {};
};

struct AudioFragment {
  uint8_t type;
  uint8_t id;
  uint8_t repeat;
  int8_t fragmentVolume;
  union {
    Tone tone;
    char file[AUDIO_FILENAME_MAXLEN+1];
  };

  AudioFragment() { clear(); };

  AudioFragment(uint16_t freq, uint16_t duration, uint16_t pause, uint8_t repeat, int8_t freqIncr, bool reset, int8_t fragmentVolume, bool pure=false, uint8_t id=0 ):
    type(FRAGMENT_TONE),
    id(id),
    repeat(repeat),
    fragmentVolume(fragmentVolume),
    tone(freq, duration, pause, freqIncr, reset, pure)
  {};

  AudioFragment(const char * filename, uint8_t repeat, int8_t fragmentVolume, uint8_t id = 0):
    type(FRAGMENT_FILE),
    id(id),
    repeat(repeat),
    fragmentVolume(fragmentVolume)
  {
    strcpy(file, filename);
  }

  void clear()
  {
    memset(reinterpret_cast<void*>(this), 0, sizeof(AudioFragment));

    this->fragmentVolume = USE_SETTINGS_VOLUME;
  }
};

class ToneContext {
  public:

    inline void clear()
    {
      memset(reinterpret_cast<void*>(this), 0, sizeof(ToneContext));

      fragment.fragmentVolume = USE_SETTINGS_VOLUME;
    }

    bool isFree() const
    {
      return fragment.type == FRAGMENT_EMPTY;
    }

    int mixBuffer(AudioBuffer *buffer, int volume, unsigned int fade);

    void setFragment(uint16_t freq, uint16_t duration, uint16_t pause, uint8_t repeat, int8_t freqIncr, bool reset, int8_t fragmentVolume, bool pure = false, uint8_t id = 0)
    {
      fragment = AudioFragment(freq, duration, pause, repeat, freqIncr, reset, fragmentVolume, pure, id);
    }

  private:
    AudioFragment fragment;

    struct {
      float step;
      float idx;
      float  volume;
      uint16_t freq;
      uint16_t duration;
      uint16_t pause;
    } state;

};

class WavContext {
  public:

    inline void clear() { fragment.clear(); };

    int mixBuffer(AudioBuffer *buffer, int volume, unsigned int fade);
    bool hasPromptId(uint8_t id) const { return fragment.id == id; };

    void setFragment(const char * filename, uint8_t repeat, int8_t fragmentVolume, uint8_t id)
    {
      fragment = AudioFragment(filename, repeat, fragmentVolume, id);
    }

    void stop(uint8_t id)
    {
      if (fragment.id == id) {
        fragment.clear();
      }
    }

  private:
    AudioFragment fragment;

    struct {
      FIL      file;
      uint8_t  codec;
      uint32_t freq;
      uint32_t size;
      uint8_t  resampleRatio;
      uint16_t readSize;
    } state;
};

class MixedContext {
#if defined(CLI)
  friend void printAudioVars();
#endif
  public:

    MixedContext()
    {
      clear();
    }

    void setFragment(const AudioFragment * frag)
    {
      if (frag) {
        fragment = *frag;
      }
    }

    inline void clear()
    {
      tone.clear();   // the biggest member of the uninon
    }

    bool isEmpty() const { return fragment.type == FRAGMENT_EMPTY; };
    bool isTone() const { return fragment.type == FRAGMENT_TONE; };
    bool isFile() const { return fragment.type == FRAGMENT_FILE; };
    bool hasPromptId(uint8_t id) const { return fragment.id == id; };
    uint8_t getPromptId() const { return fragment.id; };

    int mixBuffer(AudioBuffer *buffer, int toneVolume, int wavVolume, unsigned int fade)
    {
      if (isTone())
        return tone.mixBuffer(buffer, toneVolume, fade);
      else if (isFile())
        return wav.mixBuffer(buffer, wavVolume, fade);
      return 0;
    }

  private:
    union {
      AudioFragment fragment;   // a hack: fragment is used to access the fragment members of tone and wav
      ToneContext tone;
      WavContext wav;
    };
};

class AudioBufferFifo {
#if defined(CLI)
  friend void printAudioVars();
#endif

  private:
    // free-running counters in [0, 2*AUDIO_BUFFER_COUNT); each written by only one side
    volatile uint8_t readIdx;
    volatile uint8_t writeIdx;

    inline uint8_t nextIndex(uint8_t idx) const
    {
      return (idx >= 2 * AUDIO_BUFFER_COUNT - 1 ? 0 : idx + 1);
    }

    inline uint8_t slot(uint8_t idx) const
    {
      return idx >= AUDIO_BUFFER_COUNT ? idx - AUDIO_BUFFER_COUNT : idx;
    }

    uint8_t used() const
    {
      uint8_t w = writeIdx, r = readIdx;
      return w >= r ? w - r : w + 2 * AUDIO_BUFFER_COUNT - r;
    }

    bool full() const { return used() == AUDIO_BUFFER_COUNT; }
    bool empty() const { return readIdx == writeIdx; }

   public:
    AudioBufferFifo() : readIdx(0), writeIdx(0)
    {
      memset(audioBuffers, 0, sizeof(audioBuffers));
    }

    // returns an empty buffer to be filled with data and put back into FIFO
    // with audioPushBuffer()
    AudioBuffer *getEmptyBuffer() const
    {
      return full() ? nullptr : &audioBuffers[slot(writeIdx)];
    }

    // puts filled buffer into FIFO
    void audioPushBuffer() { writeIdx = nextIndex(writeIdx); }

    // frees the last played buffer
    void freeNextFilledBuffer() { readIdx = nextIndex(readIdx); }

    // returns a pointer to the audio buffer to be played
    const AudioBuffer *getNextFilledBuffer()
    {
      return empty() ? nullptr : &audioBuffers[slot(readIdx)];
    }
};

class AudioFragmentFifo
{
#if defined(CLI)
  friend void printAudioVars();
#endif
  private:
    // free-running counters in [0, 2*AUDIO_QUEUE_LENGTH); each written by only one side
    volatile uint8_t ridx;
    volatile uint8_t widx;
    AudioFragment fragments[AUDIO_QUEUE_LENGTH];

    uint8_t nextIdx(uint8_t idx) const
    {
      return (idx + 1) & (2 * AUDIO_QUEUE_LENGTH - 1);
    }

    uint8_t slot(uint8_t idx) const
    {
      return idx & (AUDIO_QUEUE_LENGTH - 1);
    }

    uint8_t used() const
    {
      uint8_t w = widx, r = ridx;
      return w >= r ? w - r : w + 2 * AUDIO_QUEUE_LENGTH - r;
    }

  public:
    AudioFragmentFifo() : ridx(0), widx(0), fragments() {};

    bool hasPromptId(uint8_t id)
    {
      uint8_t i = ridx;
      while (i != widx) {
        AudioFragment & fragment = fragments[slot(i)];
        if (fragment.id == id) return true;
        i = nextIdx(i);
      }
      return false;
    }

    bool removePromptById(uint8_t id)
    {
      uint8_t i = ridx;
      while (i != widx) {
        AudioFragment & fragment = fragments[slot(i)];
        if (fragment.id == id) fragment.clear();
        i = nextIdx(i);
      }
      return false;
    }

    bool empty() const
    {
      return ridx == widx;
    }

    bool full() const
    {
      return used() == AUDIO_QUEUE_LENGTH;
    }

    void clear()
    {
      widx = ridx;                      // clean the queue
    }

    const AudioFragment * get()
    {
      if (!empty()) {
        const AudioFragment * result = &fragments[slot(ridx)];
        if (!fragments[slot(ridx)].repeat--) {
          // repeat is done, move to the next fragment
          ridx = nextIdx(ridx);
        }
        return result;
      }
      return nullptr;
    }

    void push(const AudioFragment & fragment)
    {
      if (!full()) {
        // TRACE("fragment %d at %d", fragment.type, widx);
        fragments[slot(widx)] = fragment;
        widx = nextIdx(widx);
      }
    }

};

class AudioQueue {

#if defined(CLI)
  friend void printAudioVars();
#endif
  public:
    AudioQueue();
    void start() { _started = true; };
    void playTone(uint16_t freq, uint16_t len, uint16_t pause=0, uint8_t flags=0, int8_t freqIncr=0, int8_t fragmentVolume = USE_SETTINGS_VOLUME);
    void playFile(const char *filename, uint8_t flags=0, uint8_t id=0, int8_t fragmentVolume = USE_SETTINGS_VOLUME);
    void stopPlay(uint8_t id);
    void stopAll();
    void flush();
    void pause(uint16_t tLen);
    void stopSD();
    bool isPlaying(uint8_t id);
    bool isEmpty() const { return fragmentsFifo.empty(); };
    void wakeup();
    bool started() const { return _started; };
#if defined(AUDIO_UNMUTE_DELAY)
    tmr10ms_t lastAudioPlayTime = 0;
#endif

    AudioBufferFifo buffersFifo;

    // Records that a prompt's WAV was fully read so isPlaying() can keep
    // returning true for a short grace period while its audio still drains
    // from the buffer FIFO / DMA. Closes a repeat-trigger race that appears
    // when a track's length is close to the special-function repeat interval.
    void notePromptDrained(uint8_t id);

  private:
    volatile bool _started;
    MixedContext normalContext;
    WavContext   backgroundContext;
    ToneContext  priorityContext;
    ToneContext  varioContext;
    AudioFragmentFifo fragmentsFifo;

    volatile uint8_t   _lastDrainedId = 0;
    volatile tmr10ms_t _lastDrainedTime = 0;

    // Latch so an SD-starvation underrun is traced once per event (on the
    // FIFO-empty -> still-playing edge), not on every wakeup() while starved.
    bool _underrunReported = false;
};

extern uint8_t currentSpeakerVolume;
extern AudioQueue audioQueue;
#endif // !RTIF_ROLE_RT

enum {
  // IDs for special functions [0:64]
  // IDs for global functions [64:128]
  ID_PLAY_PROMPT_BASE = 128,
  ID_PLAY_FROM_SD_MANAGER = 255,
};

#if !defined(RTIF_ROLE_RT)
void codecsInit();
void audioEvent(unsigned int index);
void audioPlay(unsigned int index, uint8_t id=0);

void onKeyError();

void audioKeyPress();
void audioKeyError();
void audioTrimPress(int value);
void audioTimerCountdown(uint8_t timer, int value);
#endif // !RTIF_ROLE_RT

#if defined(AUDIO)

#define AUDIO_ERROR_MESSAGE(e)   audioEvent(e)
#if defined(RTIF_ROLE_RT)
#define AUDIO_TIMER_MINUTE(t)    rtifPlayDuration(t, 0, 0)
#else
#define AUDIO_TIMER_MINUTE(t)    playDuration(t, 0, 0)
#endif

#define AUDIO_KEY_PRESS()        audioKeyPress()
#define AUDIO_KEY_ERROR()        audioKeyError()

#define AUDIO_HELLO()            audioPlay(AUDIO_HELLO)
#define AUDIO_BYE()              audioPlay(AU_BYE, ID_PLAY_PROMPT_BASE + AU_BYE)
#define AUDIO_WARNING1()         audioEvent(AU_WARNING1)
#define AUDIO_WARNING2()         audioEvent(AU_WARNING2)
#define AUDIO_TX_BATTERY_LOW()   audioEvent(AU_TX_BATTERY_LOW)
#define AUDIO_ERROR()            audioEvent(AU_ERROR)
#define AUDIO_TIMER_COUNTDOWN(idx, val) audioTimerCountdown(idx, val)
#define AUDIO_TIMER_ELAPSED(idx) audioEvent(AU_TIMER1_ELAPSED+idx)
#define AUDIO_INACTIVITY()       audioEvent(AU_INACTIVITY)
#define AUDIO_MIX_WARNING(x)     audioEvent(AU_MIX_WARNING_1+x-1)
#define AUDIO_POT_MIDDLE(x)      audioEvent(AU_STICK1_MIDDLE+x)
#define AUDIO_TRIM_MIDDLE()      audioEvent(AU_TRIM_MIDDLE)
#define AUDIO_TRIM_MIN()         audioEvent(AU_TRIM_MIN)
#define AUDIO_TRIM_MAX()         audioEvent(AU_TRIM_MAX)
#define AUDIO_TRIM_PRESS(val)    audioTrimPress(val)
#define AUDIO_PLAY(p)            audioEvent(p)
#if defined(RTIF_ROLE_RT)
#define AUDIO_VARIO(fq, t, p, f) ((void)(fq), (void)(t), (void)(p), (void)(f))
#else
#define AUDIO_VARIO(fq, t, p, f) audioQueue.playTone(fq, t, p, f)
#endif
#define AUDIO_RSSI_ORANGE()      audioEvent(AU_RSSI_ORANGE)
#define AUDIO_RSSI_RED()         audioEvent(AU_RSSI_RED)
#define AUDIO_RAS_RED()          audioEvent(AU_RAS_RED)
#define AUDIO_TELEMETRY_CONNECTED() audioEvent(AU_TELEMETRY_CONNECTED)
#define AUDIO_TELEMETRY_LOST()   audioEvent(AU_TELEMETRY_LOST)
#define AUDIO_TELEMETRY_BACK()   audioEvent(AU_TELEMETRY_BACK)
#define AUDIO_TRAINER_CONNECTED() audioEvent(AU_TRAINER_CONNECTED)
#define AUDIO_TRAINER_LOST()     audioEvent(AU_TRAINER_LOST)
#define AUDIO_TRAINER_BACK()     audioEvent(AU_TRAINER_BACK)

#if defined(VOICE_CONTROL_SENSOR)
  #define AUDIO_HELLORADIO()      audioPlay(AU_HELLORADIO)
  #define AUDIO_OKAY()            audioPlay(AU_OKAY)
#endif

#else // AUDIO

#define AUDIO_TIMER_COUNTDOWN(idx, val) 
#define AUDIO_TIMER_ELAPSED(idx) 
#define AUDIO_TRIM_MIN()
#define AUDIO_TRIM_MAX()
#define AUDIO_TRIM_PRESS(val)
#define AUDIO_VARIO(fq, t, p, f) 
#define AUDIO_RSSI_ORANGE()
#define AUDIO_RSSI_RED()
#define AUDIO_RAS_RED()
#define AUDIO_TELEMETRY_CONNECTED()
#define AUDIO_TELEMETRY_LOST()
#define AUDIO_TELEMETRY_BACK()
#define AUDIO_TRAINER_CONNECTED()
#define AUDIO_TRAINER_LOST()
#define AUDIO_TRAINER_BACK()

#endif

enum AutomaticPromptsCategories {
  SYSTEM_AUDIO_CATEGORY,
  MODEL_AUDIO_CATEGORY,
  PHASE_AUDIO_CATEGORY,
  SWITCH_AUDIO_CATEGORY,
  LOGICAL_SWITCH_AUDIO_CATEGORY,
};

enum AutomaticPromptsEvents {
  AUDIO_EVENT_OFF,
  AUDIO_EVENT_ON,
  AUDIO_EVENT_MID,
};

#if !defined(RTIF_ROLE_RT)
void pushPrompt(uint16_t prompt, uint8_t id=0, uint8_t fragmentVolume = USE_SETTINGS_VOLUME);
void pushUnit(uint8_t unit, uint8_t idx, uint8_t id, uint8_t fragmentVolume = USE_SETTINGS_VOLUME);
void playModelName();

#define PUSH_NUMBER_PROMPT(p)    pushPrompt((p), id, fragmentVolume)
#define PUSH_UNIT_PROMPT(p, i)   pushUnit((p), (i), id, fragmentVolume)
#define PLAY_NUMBER(n, u, a)     playNumber((n), (u), (a), id, fragmentVolume)
#define PLAY_DURATION(d, att)    playDuration((d), (att), id, fragmentVolume)
#endif // !RTIF_ROLE_RT
#define PLAY_DURATION_ATT        , uint8_t flags
#define PLAY_TIME                1
#define PLAY_LONG_TIMER          2
#define LONG_TIMER_DURATION      (10 * 60)  // 10 minutes
#define IS_PLAY_TIME()           (flags & PLAY_TIME)
#define IS_PLAY_LONG_TIMER()     (flags & PLAY_LONG_TIMER)
#if defined(RTIF_ROLE_RT)
#define IS_PLAYING(id)           false
#define PLAY_VALUE(v, id)        rtifPlayValue((v), (id))
#define PLAY_FILE(f, flags, id)  rtifPlayFile((f), (flags), (id))
#else
#define IS_PLAYING(id)           audioQueue.isPlaying((id))
#define PLAY_VALUE(v, id)        playValue((v), getValue(v), (id), USE_SETTINGS_VOLUME)
#define PLAY_FILE(f, flags, id)  audioQueue.playFile((f), (flags), (id), USE_SETTINGS_VOLUME)
#define STOP_PLAY(id)            audioQueue.stopPlay((id))

#if defined(AUDIO)
#define AUDIO_RESET()            audioQueue.stopAll()
#define AUDIO_FLUSH()            audioQueue.flush()
#endif
#endif // !RTIF_ROLE_RT

#if defined(AUDIO)
#if !defined(RTIF_ROLE_RT)
  extern tmr10ms_t timeAutomaticPromptsSilence;
  void playModelEvent(uint8_t category, uint8_t index, event_t event=0);
#endif
  #define PLAY_PHASE_OFF(phase)         playModelEvent(PHASE_AUDIO_CATEGORY, phase, AUDIO_EVENT_OFF)
  #define PLAY_PHASE_ON(phase)          playModelEvent(PHASE_AUDIO_CATEGORY, phase, AUDIO_EVENT_ON)
#if defined(RTIF_ROLE_UI)
  #define PLAY_SWITCH_MOVED(sw)         // the RT sends this sound
#else
  #define PLAY_SWITCH_MOVED(sw)         playModelEvent(SWITCH_AUDIO_CATEGORY, sw)
#endif
  #define PLAY_LOGICAL_SWITCH_OFF(sw)   playModelEvent(LOGICAL_SWITCH_AUDIO_CATEGORY, sw, AUDIO_EVENT_OFF)
  #define PLAY_LOGICAL_SWITCH_ON(sw)    playModelEvent(LOGICAL_SWITCH_AUDIO_CATEGORY, sw, AUDIO_EVENT_ON)
  #define PLAY_MODEL_NAME()             playModelName()
  #define START_SILENCE_PERIOD()        timeAutomaticPromptsSilence = get_tmr10ms()
  #define IS_SILENCE_PERIOD_ELAPSED()   (get_tmr10ms()-timeAutomaticPromptsSilence > 50)
#else
  #define PLAY_PHASE_OFF(phase)
  #define PLAY_PHASE_ON(phase)
  #define PLAY_SWITCH_MOVED(sw)
  #define PLAY_LOGICAL_SWITCH_OFF(sw)
  #define PLAY_LOGICAL_SWITCH_ON(sw)
  #define PLAY_MODEL_NAME()
  #define START_SILENCE_PERIOD()
  #define IS_SILENCE_PERIOD_ELAPSED()   true
#endif

#if !defined(RTIF_ROLE_RT)
char * getAudioPath(char * path);

void referenceSystemAudioFiles();
void referenceModelAudioFiles();

bool isAudioFileReferenced(uint32_t i, char * filename/*at least AUDIO_FILENAME_MAXLEN+1 long*/);
#endif // !RTIF_ROLE_RT
