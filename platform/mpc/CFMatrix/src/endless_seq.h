// endless_seq.h - "Endless" step sequencer module for CFSample (Synth Patch Vault)
//
// SPDX-License-Identifier: MIT
// Version: 1.2.0 (control keys report when held)
//
// An independent re-implementation of the workflow of the Teenage Engineering OP-1
// "Endless" sequencer (no TE code or assets are used). It sits BETWEEN the MIDI that the
// MPC sends to the plugin and the plugin's own sound engine, like a MIDI effect inside
// the instrument:
//
//     MPC MIDI in --> EndlessSeq::process() --> MIDI for the sound engine (CFSample voices)
//
// The module never touches audio. Any instrument built with the MPC Plugin SDK can embed
// it: call process() at the top of the instrument's process() and feed the returned events
// to the voice engine instead of ctx.midi.
//
// Workflow
//   RECORD (Rec on): play notes/chords on the keyboard. Each note or chord becomes one step
//     when all keys are released. Control keys (3 keys starting at "Ctrl Keys"):
//       base     = add REST (empty step)
//       base + 1 = add TIE  (extends the previous step by one step)
//       base + 2 = UNDO     (delete the last step)
//     The same actions exist as touch-screen buttons (Add Rest / Add Tie / Undo / Clear).
//   PLAY (Rec off): press a key -> the sequence plays transposed (Root key = original pitch).
//     Release -> stops (unless Hold). With the MPC playing, steps lock to the MPC grid
//     (start quantised to the next step); with the MPC stopped, an internal clock at the
//     MPC tempo starts immediately.
//   CRANK: steps advance only when the "Crank Pos" Q-Link is turned (one step per value;
//     turning back steps backwards). Notes are held until the next step.
//
// Real-time rules: no allocation, locks or I/O in process(). Fixed-size arrays only.

#ifndef CF_ENDLESS_SEQ_H
#define CF_ENDLESS_SEQ_H

#include "mpc_plugin.h"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace cf {

// ---------------------------------------------------------------------------
// Tables shared with the plugin's parameter declarations
// ---------------------------------------------------------------------------

struct EndlessNoteValue { const char* name; double beats; bool swingable; };
static const EndlessNoteValue kEndlessNoteValues[] = {
    {"1/32", 0.125, false}, {"1/16T", 1.0 / 6.0, false}, {"1/16", 0.25, true}, {"1/8T", 1.0 / 3.0, false},
    {"1/8", 0.5, true},     {"1/4T", 2.0 / 3.0, false},  {"1/4", 1.0, false},
};
constexpr int kEndlessNumNoteValues = (int)(sizeof(kEndlessNoteValues) / sizeof(kEndlessNoteValues[0]));
constexpr int kEndlessDefaultNoteValue = 2;   // 1/16

// Trigger patterns: 'x' = the clock tick plays the next step, '.' = silent tick (sequence waits).
static const char* const kEndlessPatterns[] = {
    "x", "x.", "xx.", "x.x.", "xxx.", "x..", "xx.x", "x.xx",
    "xx..", "x.x..", "xx.x.", "x..x..", "xxx.x.", "x.xx.x.", "xx.xx.x.", "x..x..x.",
};
constexpr int kEndlessNumPatterns = (int)(sizeof(kEndlessPatterns) / sizeof(kEndlessPatterns[0]));

enum EndlessDirection { kDirForward = 0, kDirReverse, kDirRandom, kDirPingPong, kEndlessNumDirections };
enum EndlessVelMode   { kVelRecorded = 0, kVelKey, kVelFixed, kEndlessNumVelModes };

inline std::vector<std::string> endlessNoteValueNames() { std::vector<std::string> v; for (const auto& n : kEndlessNoteValues) v.push_back(n.name); return v; }
inline std::vector<std::string> endlessPatternNames()   { std::vector<std::string> v; for (const char* p : kEndlessPatterns) v.push_back(p); return v; }
inline std::vector<std::string> endlessDirectionNames() { return {"Fwd", "Rev", "Random", "PingPong"}; }
inline std::vector<std::string> endlessVelModeNames()   { return {"Rec", "Key", "Fixed"}; }

// MPC naming: note 60 = C3, 36 = C1.
inline void endlessNoteName(int note, char* buf, size_t n)
{
    static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (note < 0 || note > 127) { std::snprintf(buf, n, "Off"); return; }
    std::snprintf(buf, n, "%s%d", names[note % 12], note / 12 - 2);
}

// ---------------------------------------------------------------------------
// Settings read once per block from the plugin parameters
// ---------------------------------------------------------------------------

struct EndlessSettings
{
    bool  enabled = true;
    bool  rec = false;
    bool  hold = false;
    bool overlay = false, monitor = false;
    bool  crank = false;
    int   noteValue = kEndlessDefaultNoteValue;
    float swing = 0.5f;        // 0.50 .. 0.75 (applied to 1/16 and 1/8 only, like the OP-1)
    float gate = 0.8f;         // 0.10 .. 1.00 of a step (1.00 = legato until next step)
    int   direction = kDirForward;
    int   pattern = 0;
    int   rotate = 0;
    int   octave = 0;          // -3 .. +3
    int   velMode = kVelRecorded;
    int   crankPos = 0;        // 0 .. 127, each change = one step
    int   ctrlBase = 36;       // first control key (MIDI note), -1 = control keys off
    int   root = 60;           // key that plays the sequence at its recorded pitch
    // Clock: 0 = follow the MPC (its tempo; locked to its grid while it plays),
    // otherwise the sequencer's own tempo in BPM (free-running, ignores the MPC transport).
    double clockBpm = 0.0;
    // Button actions (true for exactly one block when the user taps the button).
    bool  addRest = false, addTie = false, undo = false, clear = false;
};

// ---------------------------------------------------------------------------
// The sequencer
// ---------------------------------------------------------------------------

class EndlessSeq
{
public:
    static constexpr int kMaxSteps = 128;   // same capacity as the OP-1
    static constexpr int kMaxChord = 6;
    static constexpr int kMaxOut   = 1024;  // output events per block
    static constexpr int kMidiCh   = 0;

    enum StepType : uint8_t { kStepNote = 0, kStepRest = 1, kStepTie = 2 };
    struct Step
    {
        uint8_t type = kStepRest;
        uint8_t count = 0;
        uint8_t note[kMaxChord] = {0};
        uint8_t vel[kMaxChord] = {0};
    };

    void setSampleRate(double sr) { sampleRate_ = sr > 1000.0 ? sr : 44100.0; }

    // Clears playback state (not the recorded steps). Audio thread or before processing.
    void resetPlayback()
    {
        running_ = false; sounding_ = 0; gateOffAbs_ = -1; keysDown_ = 0;
        std::memset(keyHeld_, 0, sizeof(keyHeld_));
        recHeld_ = 0; pendingCount_ = 0; pendingCommitted_ = false;
        lastCrank_ = -1; transpose_ = 0;
        std::memset(manual_,0,sizeof manual_); lastStep_=-1;
    }

    int cursor() const {
        if(s_.rec && pendingCount_ && !pendingCommitted_ && length_<kMaxSteps) return length_;
        return running_ && lastStep_>=0 && lastStep_<length_ ? lastStep_ : length_-1;
    }
    Step preview(int i) const {
        if(i<length_) return steps_[i];
        Step st;
        if(i==length_ && i<kMaxSteps && s_.rec && !pendingCommitted_ && pendingCount_){
            st.type=kStepNote;st.count=pendingCount_;
            for(int j=0;j<pendingCount_;j++)st.note[j]=pendingNote_[j];
        }
        return st;
    }
    int length() const { return length_; }
    const Step& step(int i) const { return steps_[i]; }
    bool isRunning() const { return running_; }
    // v1.2: control keys held right now (bit 0 = Rest key, bit 1 = Tie key, bit 2 = Undo key),
    // so the screen can light the matching button while the key is down.
    uint8_t ctrlHeld() const { return ctrlHeld_; }

    // ---- state (called on the UI thread) ----------------------------------
    // Saving copies a snapshot published by the audio thread, so it never reads a half-written step.
    void save(std::vector<uint8_t>& out) const
    {
        Step tmp[kMaxSteps]; int len = 0;
        for (int tries = 0; tries < 1000; ++tries)
        {
            const uint32_t v1 = editVersion_.load(std::memory_order_acquire);
            if (v1 & 1u) continue;
            len = length_;
            std::memcpy(tmp, steps_, sizeof(tmp));
            if (editVersion_.load(std::memory_order_acquire) == v1) break;
        }
        out.push_back('E'); out.push_back('N'); out.push_back('D'); out.push_back(1);   // magic + version
        out.push_back((uint8_t)len);
        for (int i = 0; i < len; ++i)
        {
            out.push_back(tmp[i].type); out.push_back(tmp[i].count);
            for (int k = 0; k < kMaxChord; ++k) { out.push_back(tmp[i].note[k]); out.push_back(tmp[i].vel[k]); }
        }
    }

    // Parses into a pending buffer; the audio thread swaps it in at the next block.
    bool load(const uint8_t* d, size_t n)
    {
        if (n < 5 || d[0] != 'E' || d[1] != 'N' || d[2] != 'D' || d[3] != 1) return false;
        const int len = d[4];
        const size_t per = 2 + 2 * kMaxChord;
        if (len > kMaxSteps || n < 5 + (size_t)len * per) return false;
        if (loadPending_.load(std::memory_order_acquire)) return false;   // previous load not consumed yet
        const uint8_t* p = d + 5;
        for (int i = 0; i < len; ++i, p += per)
        {
            Step& s = loadSteps_[i];
            s.type = p[0] <= kStepTie ? p[0] : (uint8_t)kStepRest;
            s.count = p[1] <= kMaxChord ? p[1] : (uint8_t)kMaxChord;
            for (int k = 0; k < kMaxChord; ++k) { s.note[k] = p[2 + 2 * k] & 127; s.vel[k] = p[3 + 2 * k] & 127; }
            if (s.type == kStepNote && s.count == 0) s.type = kStepRest;
        }
        loadLength_ = len;
        loadPending_.store(true, std::memory_order_release);
        return true;
    }

    // ---- the audio-thread entry point --------------------------------------
    // in/nIn: the block's MIDI from the MPC (sorted). Writes the engine's MIDI to out (sorted).
    // Returns the number of output events.
    int process(const EndlessSettings& s, const mpc::Transport& t, int numFrames,
                const mpc::MidiEvent* in, int nIn, mpc::MidiEvent* out, int maxOut)
    {
        out_ = out; nOut_ = 0; maxOut_ = maxOut < kMaxOut ? maxOut : kMaxOut;
        if(s_.monitor && (!s.monitor || !s.overlay || s.rec || !s.enabled || s.clear)){
            for(int k=0;k<128;k++)if(manual_[k])releaseManual(k,0);
        }
        s_ = s;
        if (s_.noteValue < 0 || s_.noteValue >= kEndlessNumNoteValues) s_.noteValue = kEndlessDefaultNoteValue;
        if (s_.pattern < 0 || s_.pattern >= kEndlessNumPatterns) s_.pattern = 0;

        consumePendingLoad();

        // Tempo: the MPC's bpm drives both the host-synced and the free clock.
        const bool freeClock = s_.clockBpm >= 20.0 && s_.clockBpm <= 999.0;
        const double bpm = freeClock ? s_.clockBpm : ((t.bpm > 1.0 && t.bpm < 999.0) ? t.bpm : 120.0);
        pps_ = bpm / 60.0 / sampleRate_;   // quarter notes per sample
        hostPlaying_ = !freeClock && t.playing && t.ppqValid;   // own clock: never follows the MPC grid
        hostPpq_ = t.ppqPos;
        // Host jumped (loop back or relocation) while we follow it: re-anchor to its grid.
        if (running_ && clockIsHost_ && hostPlaying_ && expectedHostPpq_ >= 0.0 && std::fabs(hostPpq_ - expectedHostPpq_) > 1e-3)
            nextGrid_ = (long long)std::ceil(hostPpq_ / stepBeatsFor(s_.noteValue) - 1e-6);

        // ---- mode changes that stop playback --------------------------------
        if (!s_.enabled || s_.rec)
        {
            if (running_) stop(0);
            if (!s_.rec) { recHeld_ = 0; pendingCount_ = 0; }
        }
        if (s_.clear) { stopIfRunning(0); clearSteps(); }
        if (s_.enabled && s_.rec)
        {
            if (s_.undo)    undoStep();
            if (s_.addRest) addSpecial(kStepRest);
            if (s_.addTie)  addSpecial(kStepTie);
        }
        // Division changed while running: re-anchor the grid.
        if (running_ && s_.noteValue != lastNoteValue_) reanchor(0);
        lastNoteValue_ = s_.noteValue;
        // Hold switched off with no key down: stop.
        if (running_ && !s_.hold && !s_.crank && keysDown_ == 0) stop(0);
        // Host transport started/stopped under us: switch clock source, keep playing.
        if (running_ && !s_.crank && hostPlaying_ != clockIsHost_) reanchor(0);
        // Sequence emptied while running.
        if (running_ && length_ == 0) stop(0);

        // ---- crank: knob movement = steps, at the start of the block -------
        if (s_.enabled && !s_.rec && s_.crank && length_ > 0)
        {
            if (lastCrank_ < 0) lastCrank_ = s_.crankPos;
            int delta = s_.crankPos - lastCrank_;
            lastCrank_ = s_.crankPos;
            if (delta != 0 && !running_) startCrank();
            const int dirSign = delta > 0 ? 1 : -1;
            for (int n = delta > 0 ? delta : -delta; n > 0; --n) crankTick(0, dirSign);
        }
        else lastCrank_ = s_.crankPos;
        if (running_ && !s_.crank && clockIsCrank_) stop(0);   // crank switched off
        if (running_ && s_.crank && !clockIsCrank_) { stop(0); startCrank(); }   // crank switched on

        // ---- walk the block: input events, clock ticks and gate offs, in time order ----
        int e = 0;
        int pos = 0;
        for (;;)
        {
            const int evOff   = e < nIn ? clampOff(in[e].sampleOffset, numFrames) : numFrames;
            const int tickOff = nextTickOffset(numFrames);
            const int gateOff = nextGateOffset(numFrames);
            int next = evOff;
            if (gateOff < next) next = gateOff;
            if (tickOff < next) next = tickOff;
            if (next >= numFrames) break;
            pos = next;
            // Order at the same sample: gate off -> input -> tick.
            if (gateOff == pos)      { releaseSounding(pos); gateOffAbs_ = -1; }
            else if (evOff == pos)   { handleInput(in[e], pos); ++e; }
            else                     { clockTick(pos); }
        }
        (void)pos;

        // Advance the free-running clock and the absolute sample counter.
        if (running_ && !clockIsHost_ && !clockIsCrank_) freePpqAtBlockStart_ += pps_ * numFrames;
        blockStartAbs_ += numFrames;
        expectedHostPpq_ = hostPpq_ + pps_ * numFrames;
        return nOut_;
    }

private:
    // ---- output ------------------------------------------------------------
    void emit(const mpc::MidiEvent& ev)
    {
        if (nOut_ < maxOut_) out_[nOut_++] = ev;   // events are produced in time order
    }
    void noteOn(int note, int vel, int off)  { emit(mpc::MidiEvent::noteOn(kMidiCh, note, vel < 1 ? 1 : (vel > 127 ? 127 : vel), off)); }
    void noteOff(int note, int off)          { emit(mpc::MidiEvent::noteOff(kMidiCh, note, off)); }

    static int clampOff(int off, int numFrames) { return off < 0 ? 0 : (off >= numFrames ? numFrames - 1 : off); }

    // ---- recorded steps ------------------------------------------------------
    void beginEdit() { editVersion_.fetch_add(1, std::memory_order_acq_rel); }   // -> odd
    void endEdit()   { editVersion_.fetch_add(1, std::memory_order_acq_rel); }   // -> even

    void consumePendingLoad()
    {
        if (!loadPending_.load(std::memory_order_acquire)) return;
        stopIfRunning(0);
        beginEdit();
        std::memcpy(steps_, loadSteps_, sizeof(steps_));
        length_ = loadLength_;
        endEdit();
        loadPending_.store(false, std::memory_order_release);
    }

    void clearSteps() { beginEdit(); length_ = 0; endEdit(); pendingCount_ = 0; }

    void undoStep()
    {
        if (pendingCount_ > 0 && !pendingCommitted_) { pendingCount_ = 0; return; }   // drop the chord being held
        if (length_ > 0) { beginEdit(); --length_; endEdit(); }
    }

    void commitPending()
    {
        if (pendingCount_ == 0 || pendingCommitted_) return;
        if (length_ < kMaxSteps)
        {
            beginEdit();
            Step& st = steps_[length_];
            st.type = kStepNote; st.count = (uint8_t)pendingCount_;
            for (int k = 0; k < kMaxChord; ++k) { st.note[k] = k < pendingCount_ ? pendingNote_[k] : 0; st.vel[k] = k < pendingCount_ ? pendingVel_[k] : 0; }
            ++length_;
            endEdit();
        }
        pendingCommitted_ = true;
    }

    void addSpecial(uint8_t type)
    {
        commitPending();   // "hold a key + Tie" = that note, then a tie (OP-1 long note)
        if (length_ >= kMaxSteps) return;
        beginEdit();
        Step& st = steps_[length_];
        st = Step(); st.type = type;
        ++length_;
        endEdit();
    }

    // ---- input ------------------------------------------------------------------
    bool isCtrlKey(int note) const { return s_.ctrlBase >= 0 && note >= s_.ctrlBase && note <= s_.ctrlBase + 2; }

    void handleInput(const mpc::MidiEvent& ev, int off)
    {
        mpc::MidiEvent e = ev; e.sampleOffset = off;
        if (!s_.enabled) { emit(e); return; }

        if (e.isAllNotesOff())
        {
            std::memset(manual_,0,sizeof manual_);
            // MPC Stop button: stop everything, forget held keys and the latch.
            stopIfRunning(off);
            keysDown_ = 0; std::memset(keyHeld_, 0, sizeof(keyHeld_));
            recHeld_ = 0; if (!pendingCommitted_) pendingCount_ = 0;
            ctrlHeld_ = 0;
            emit(e);
            return;
        }

        const bool on = e.isNoteOn(), offEv = e.isNoteOff();
        if (!on && !offEv) { emit(e); return; }   // CCs, pitch bend, aftertouch -> sound engine
        const int note = e.note();
        if (offEv && ctrlHeld_ && s_.ctrlBase >= 0 && note >= s_.ctrlBase && note <= s_.ctrlBase + 2)
            ctrlHeld_ &= (uint8_t)~(1u << (note - s_.ctrlBase));

        if(offEv && manual_[note]){releaseManual(note,off);return;}
        if (s_.rec)
        {
            if (isCtrlKey(note))
            {
                if (on)
                {
                    const int k = note - s_.ctrlBase;
                    ctrlHeld_ |= (uint8_t)(1u << k);
                    if (k == 0) addSpecial(kStepRest);
                    else if (k == 1) addSpecial(kStepTie);
                    else undoStep();
                }
                return;   // control keys make no sound
            }
            emit(e);      // audition while recording
            if (on)
            {
                if (pendingCommitted_ || recHeld_ == 0) { pendingCount_ = 0; pendingCommitted_ = false; }
                bool dup = false;
                for (int k = 0; k < pendingCount_; ++k) if (pendingNote_[k] == note) dup = true;
                if (!dup && pendingCount_ < kMaxChord) { pendingNote_[pendingCount_] = (uint8_t)note; pendingVel_[pendingCount_] = (uint8_t)e.velocity(); ++pendingCount_; }
                ++recHeld_;
            }
            else
            {
                if (recHeld_ > 0) --recHeld_;
                if (recHeld_ == 0) { commitPending(); pendingCount_ = 0; pendingCommitted_ = false; }
            }
            return;
        }

        // ---- play mode ----
        if(s_.overlay && on){
            if(length_ && !running_){
                transpose_=0; keyVel_=100;
                if(s_.crank)startCrank();else start(off);
            }
            if(s_.monitor && !manual_[note]){
                manual_[note]=true;
                if(!loopNote(note))emit(e);
            }
            return;
        }
        if (length_ == 0) { emit(e); return; }   // nothing recorded: plain instrument

        if (on)
        {
            if (!keyHeld_[note]) { keyHeld_[note] = 1; ++keysDown_; }
            transpose_ = note - s_.root;
            keyVel_ = e.velocity();
            if (!running_)
            {
                if (s_.crank) startCrank();
                else start(off);
            }
        }
        else
        {
            if (keyHeld_[note]) { keyHeld_[note] = 0; if (keysDown_ > 0) --keysDown_; }
            if (keysDown_ == 0 && !s_.hold && !s_.crank) stop(off);
        }
    }

    // ---- clock --------------------------------------------------------------------
    static double stepBeatsFor(int nv) { return kEndlessNoteValues[(nv >= 0 && nv < kEndlessNumNoteValues) ? nv : kEndlessDefaultNoteValue].beats; }
    double stepBeats() const { return stepBeatsFor(s_.noteValue); }
    double swingDelayBeats() const
    {
        if (!kEndlessNoteValues[s_.noteValue].swingable) return 0.0;
        const double sw = s_.swing < 0.5f ? 0.5 : (s_.swing > 0.75f ? 0.75 : (double)s_.swing);
        return (sw - 0.5) * 2.0 * stepBeats();
    }
    double clockPpqAtBlockStart() const { return clockIsHost_ ? hostPpq_ : freePpqAtBlockStart_; }

    void start(int off)
    {
        running_ = true; clockIsCrank_ = false; tickCount_ = 0; pingDir_ = 1;
        nextIdx_ = firstIndex();
        clockIsHost_ = hostPlaying_;
        if (clockIsHost_)
        {
            const double ppq = hostPpq_ + pps_ * off;
            nextGrid_ = (long long)std::ceil(ppq / stepBeats() - 1e-6);   // quantised to the next step
        }
        else
        {
            freePpqAtBlockStart_ = -pps_ * off;   // the free clock reads 0.0 at the key press
            nextGrid_ = 0;                        // first step plays immediately
        }
    }

    void startCrank()
    {
        running_ = true; clockIsCrank_ = true; clockIsHost_ = false; tickCount_ = 0; pingDir_ = 1;
        crankIdx_ = -1;
    }

    void stop(int off) { releaseSounding(off); gateOffAbs_ = -1; running_ = false; clockIsCrank_ = false; }
    void stopIfRunning(int off) { if (running_) stop(off); else { releaseSounding(off); gateOffAbs_ = -1; } }

    void reanchor(int off)
    {
        if (clockIsCrank_) return;
        clockIsHost_ = hostPlaying_;
        if (clockIsHost_) nextGrid_ = (long long)std::ceil((hostPpq_ + pps_ * off) / stepBeats() - 1e-6);
        else { freePpqAtBlockStart_ = -pps_ * off; nextGrid_ = 1; }   // continue one step later
    }

    // Sample offset of the next clock tick inside this block, or numFrames if none.
    int nextTickOffset(int numFrames)
    {
        if (!running_ || clockIsCrank_) return numFrames;
        const double base = clockPpqAtBlockStart();
        // More than a step behind (should not happen): resync instead of firing a burst of steps.
        if ((double)nextGrid_ * stepBeats() < base - stepBeats())
            nextGrid_ = (long long)std::ceil(base / stepBeats() - 1e-6);
        double tickPpq = (double)nextGrid_ * stepBeats() + ((nextGrid_ & 1) ? swingDelayBeats() : 0.0);
        double offD = (tickPpq - base) / pps_;
        // A tick that should already have happened (e.g. after re-anchoring) plays now.
        if (offD < 0.0) offD = 0.0;
        const int o = (int)std::ceil(offD - 1e-6);
        return o < numFrames ? o : numFrames;
    }

    int nextGateOffset(int numFrames) const
    {
        if (gateOffAbs_ < 0) return numFrames;
        long long o = gateOffAbs_ - blockStartAbs_;
        if (o < 0) o = 0;
        return o < numFrames ? (int)o : numFrames;
    }

    int firstIndex()
    {
        if (length_ <= 0) return 0;
        switch (s_.direction)
        {
            case kDirReverse: return length_ - 1;
            case kDirRandom:  return (int)(rand() % (uint32_t)length_);
            default:          return 0;
        }
    }

    int advance(int i)
    {
        const int n = length_;
        if (n <= 1) return 0;
        switch (s_.direction)
        {
            case kDirReverse: return (i - 1 + n) % n;
            case kDirRandom:  return (int)(rand() % (uint32_t)n);
            case kDirPingPong:
            {
                int j = i + pingDir_;
                if (j >= n) { pingDir_ = -1; j = n - 2; }
                else if (j < 0) { pingDir_ = 1; j = 1; }
                return j;
            }
            default: return (i + 1) % n;
        }
    }

    bool patternBit(long long tick) const
    {
        const char* p = kEndlessPatterns[s_.pattern];
        const int len = (int)std::strlen(p);
        // Rotation moves the dots: a positive rotate shifts the pattern to the right.
        const int idx = (int)(((tick - s_.rotate) % len + len) % len);
        return p[idx] == 'x';
    }

    void clockTick(int off)
    {
        const long long tick = tickCount_++;
        ++nextGrid_;
        if (length_ == 0) { stop(off); return; }
        if (!patternBit(tick)) { releaseSounding(off); gateOffAbs_ = -1; return; }   // silent tick, sequence waits

        if (nextIdx_ >= length_) nextIdx_ = 0;
        const int idx = nextIdx_;
        nextIdx_ = advance(idx);
        playStep(idx, off, /*legato=*/false, patternBit(tick + 1));
    }

    void crankTick(int off, int dirSign)
    {
        if (length_ == 0) return;
        if (crankIdx_ < 0) crankIdx_ = dirSign > 0 ? 0 : length_ - 1;
        else crankIdx_ = ((crankIdx_ + dirSign) % length_ + length_) % length_;
        playStep(crankIdx_, off, /*legato=*/true, true);
    }

    // Play step idx. With legato the notes are held until the next step (crank mode).
    void playStep(int idx, int off, bool legato, bool nextTickPlays)
    {
        lastStep_=idx;
        const Step& st = steps_[idx];
        if (st.type == kStepTie)
        {
            if (sounding_ == 0) { gateOffAbs_ = -1; return; }   // tie after a rest: stays silent
            scheduleGate(off, legato, nextTickPlays);           // keep the notes, extend them
            return;
        }
        releaseSounding(off);
        gateOffAbs_ = -1;
        if (st.type == kStepRest) return;

        for (int k = 0; k < st.count && k < kMaxChord; ++k)
        {
            int n = (int)st.note[k] + transpose_ + 12 * s_.octave;
            while (n > 127) n -= 12;
            while (n < 0) n += 12;
            int v = st.vel[k];
            if (s_.velMode == kVelKey) v = keyVel_ > 0 ? keyVel_ : 100;
            else if (s_.velMode == kVelFixed) v = 100;
            bool already = false;
            for (int j = 0; j < sounding_; ++j) if (soundingNote_[j] == n) already = true;
            if (already) continue;
            if(!manual_[n])noteOn(n, v, off);
            soundingNote_[sounding_++] = (uint8_t)n;
        }
        scheduleGate(off, legato, nextTickPlays);
    }

    void scheduleGate(int off, bool legato, bool nextTickPlays)
    {
        gateOffAbs_ = -1;
        if (legato) return;                                   // crank: held until next step
        // Next step is a tie that will actually play: keep the notes sounding through it.
        if (nextTickPlays && nextIdx_ < length_ && steps_[nextIdx_].type == kStepTie) return;
        if (s_.gate >= 0.999f) return;                        // 100 %: legato, the next step releases
        double samples = (double)s_.gate * stepBeats() / pps_;
        if (samples < 1.0) samples = 1.0;
        gateOffAbs_ = blockStartAbs_ + off + (long long)samples;
    }

    void releaseSounding(int off)
    {
        for (int j = 0; j < sounding_; ++j) if(!manual_[soundingNote_[j]])noteOff(soundingNote_[j], off);
        sounding_ = 0;
    }

    uint32_t rand() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return rng_; }

    // ---- data -----------------------------------------------------------------------
    // A sequenced and a live key of the same pitch share one note-off.
    bool manual_[128]{};
    int lastStep_=-1;
    bool loopNote(int note) const {
        for(int j=0;j<sounding_;j++)if(soundingNote_[j]==note)return true;
        return false;
    }
    void releaseManual(int note,int off){
        manual_[note]=false;
        if(!loopNote(note))noteOff(note,off);
    }
    Step steps_[kMaxSteps];
    int length_ = 0;
    std::atomic<uint32_t> editVersion_{0};

    Step loadSteps_[kMaxSteps];
    int loadLength_ = 0;
    std::atomic<bool> loadPending_{false};

    EndlessSettings s_;
    double sampleRate_ = 44100.0;
    double pps_ = 120.0 / 60.0 / 44100.0;

    // recording
    uint8_t pendingNote_[kMaxChord] = {0}, pendingVel_[kMaxChord] = {0};
    int pendingCount_ = 0, recHeld_ = 0;
    bool pendingCommitted_ = false;

    // play keys
    uint8_t keyHeld_[128] = {0};
    int keysDown_ = 0, transpose_ = 0, keyVel_ = 100;

    // clock / playback
    bool running_ = false, clockIsHost_ = false, clockIsCrank_ = false, hostPlaying_ = false;
    double hostPpq_ = 0.0, expectedHostPpq_ = -1.0, freePpqAtBlockStart_ = 0.0;
    long long nextGrid_ = 0, tickCount_ = 0, blockStartAbs_ = 0, gateOffAbs_ = -1;
    int nextIdx_ = 0, pingDir_ = 1, crankIdx_ = -1, lastCrank_ = -1, lastNoteValue_ = kEndlessDefaultNoteValue;
    uint8_t soundingNote_[kMaxChord * 2] = {0};
    int sounding_ = 0;
    uint8_t ctrlHeld_ = 0;
    uint32_t rng_ = 0x9E3779B9u;

    mpc::MidiEvent* out_ = nullptr;
    int nOut_ = 0, maxOut_ = 0;
};

} // namespace cf

#endif
