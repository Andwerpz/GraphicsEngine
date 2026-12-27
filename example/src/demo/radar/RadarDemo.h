#pragma once

#include <chrono>
#include <iostream>
#include <thread>
#include <complex>
#include <bitset>
#include <condition_variable>
#include <coroutine>
#include <generator>

#include <engine/ui/UINode.h>
#include <engine/util/file.h>

#include <util/Pipeline.h>

#include "ConstellationDiagram.h"

using namespace engine;

class RadarDemo : public ui::UINode {

    static constexpr size_t NR_PRNS = 32;
    static constexpr size_t PRN_LENGTH = 1023;

    // code phase selection for L1 C/A PRN G2
    // 1-indexed
    static constexpr std::array<std::pair<int, int>, NR_PRNS> G2_PHASE_SELECTION {{
        {2, 6},  {3, 7},  {4, 8},  {5, 9},
        {1, 9},  {2, 10}, {1, 8},  {2, 9},
        {3, 10}, {2, 3},  {3, 4},  {5, 6},
        {6, 7},  {7, 8},  {8, 9},  {9, 10},
        {1, 4},  {2, 5},  {3, 6},  {4, 7},
        {5, 8},  {6, 9},  {1, 3},  {4, 6},
        {5, 7},  {6, 8},  {7, 9},  {8, 10},
        {1, 6},  {2, 7},  {3, 8},  {4, 9},
    }};

    // user should be able to poll for IQSamples
    class SampleSource {
    public:
        // should return true when out is populated with the next sample
        // returns false otherwise
        virtual bool poll(IQSample& out) = 0;

        // get the number of samples per second this source should make available
        virtual uint64_t get_rate() = 0;
    };

    // a sample source that already has all of its samples stored in memory
    class MockSampleSource : public SampleSource {
    public:
        MockSampleSource(
            std::vector<std::byte>&& data
        ) : data(std::move(data))
        {   
            assert(this->data.size() % 4 == 0);
            nr_samples = this->data.size() / 4;
            reset();
        }

        bool poll(IQSample& out) override {
            // recompute how many samples should be available
            std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start_time;
            size_t avail = std::min(nr_samples, static_cast<size_t>(elapsed.count() * rate));

            // poll sample
            if(sample_ptr >= avail) return false;
            out = decode_sample(sample_ptr ++);
            return true;
        }

        uint64_t get_rate() override {
            return rate;
        }

        // resets sample pointer back to the start
        void reset() {
            start_time = std::chrono::steady_clock::now();
        }

    private:
        std::complex<double> decode_sample(size_t index) {
            assert((index + 1) * 4 <= data.size());
            int16_t I = static_cast<int16_t>((uint16_t) data[index * 4 + 0] + ((uint16_t) data[index * 4 + 1] << 8U));
            int16_t Q = static_cast<int16_t>((uint16_t) data[index * 4 + 2] + ((uint16_t) data[index * 4 + 3] << 8U));
            return std::complex<double> {
                (float) I / (float) std::numeric_limits<int16_t>::max(),
                (float) Q / (float) std::numeric_limits<int16_t>::max()
            };
        }

        // byte encoded IQ samples
        // should be pairs of 16-bit little endian signed integers
        std::vector<std::byte> data;
        size_t nr_samples;
        size_t sample_ptr = 0;

        // rate in samples/sec at which samples 'arrive' at this source to be exposed to the user
        // this rate is measured in realtime
        size_t rate = 4'000'000;

        // the time we started 'sampling' from this source
        std::chrono::steady_clock::time_point start_time;
    };

    // sample source that reads from hardware
    class HardwareSampleSource : public SampleSource {
        // TODO
    };

    // a thread safe ring buffer that indexes its elements with a monotonically increasing index
    template <typename T>
    class Stream {
    public:
        Stream(size_t capacity) : buf(capacity) {}

        void push(std::span<const T> block) {
            {
                std::lock_guard lock(mutex);
                if(closed) return;
                for(const auto& s : block) buf[(written ++) % buf.size()] = s;
            }
            cv.notify_all();
        }

        // tries to read all elements in range [start, start + out.size())
        // returns true on success, false on failure
        bool read(uint64_t start, std::span<T> out) {
            std::unique_lock lock(mutex);
            const uint64_t end = start + out.size();
            cv.wait(lock, [&]{ return closed || written >= end; });
            if(written < end || written - start > buf.size() || closed) return false;
            for(size_t i = 0; i < out.size(); i++) {
                out[i] = buf[(start + i) % buf.size()];
            }
            return true;
        }

        // makes the ring not accept any further inputs
        void close() {
            {
                std::lock_guard lock(mutex);
                closed = true;
            }
            cv.notify_all();
        }

        uint64_t get_written() {
            {
                std::lock_guard lock(mutex);
                return written;
            }
        }

    private:
        std::vector<T> buf;

        // how many samples have been written to this ring
        uint64_t written = 0;

        // whether or not this ring is accepting input
        bool closed = false;

        std::mutex mutex;
        std::condition_variable cv;
    };

    template <typename T>
    class RollingAverage {
    public:
        RollingAverage(size_t capacity) : capacity(capacity) {
            if(capacity == 0) engine::util::throw_error("capacity should be greater than 0");
        }

        bool has_avg() {
            return q.size() == capacity;
        }
        T get_avg() {
            if(!has_avg()) engine::util::throw_error("can only query average when full");
            return sum / q.size();
        }
        void insert(T val) {
            sum += val;
            q.push(val);
            while(q.size() > capacity) {
                sum -= q.front();
                q.pop();
            }
        }
        void clear() {
            while(q.size()) {
                q.pop();
            }
        }

    private:
        T sum;
        std::queue<T> q;
        size_t capacity;
    };

    class FFT {
    public:
        explicit FFT(size_t n) : n(n), w(n) {
            for(size_t k = 0; k < n; k++) {
                double a = -2.0 * std::numbers::pi * k / n;
                w[k] = IQSample(std::cos(a), std::sin(a));
            }
        }

        std::vector<IQSample> forward(const std::vector<IQSample>& in) const {
            assert(in.size() == n);
            std::vector<IQSample> out(n), scratch(n);
            step(in.data(), out.data(), n, 1, scratch);
            return out;
        }

        std::vector<IQSample> inverse(std::vector<IQSample> in) const {
            for(auto& x : in) x = std::conj(x);
            auto out = forward(in);
            for(auto& x : out) x = std::conj(x) / double(n);
            return out;
        }

        // computes res[x] = \sum_{i = 0}^{n - 1} a[(i + x) % n] * b[i] 
        std::vector<IQSample> correlate(std::vector<IQSample> a, std::vector<IQSample> b) const {
            std::vector<IQSample> ta = forward(a);
            std::reverse(b.begin() + 1, b.end());
            std::vector<IQSample> tb = forward(b);
            for(int i = 0; i < n; i++) {
                ta[i] *= tb[i];
            }
            return inverse(ta);
        }

    private:
        void step(
            const IQSample* in,
            IQSample* out,
            size_t len,
            size_t stride,
            std::vector<IQSample>& t
        ) const {
            if(len == 1) {
                out[0] = in[0];
                return;
            }
            size_t p = 2;   // smallest factor of len
            while(len % p) p++;
            size_t m = len / p;
            for(size_t r = 0; r < p; r++) {
                step(in + r * stride, out + r * m, m, stride * p, t);
            }
            for(size_t k = 0; k < m; k++) {
                for(size_t r = 0; r < p; r++) {
                    t[r] = out[r * m + k] * w[(r * k * stride) % n];
                }
                for(size_t q = 0; q < p; q++) {
                    IQSample sum {};
                    for(size_t r = 0; r < p; r++) {
                        sum += t[r] * w[(r * q * m * stride) % n];
                    }   
                    out[q * m + k] = sum;
                }
            }
        }

        size_t n;
        std::vector<IQSample> w;
    };

    struct Subframe {
        // each word is 30 bits
        //   24 data bits and 6 parity bits
        //   after deframing, only the 24 parity bits remain in MSB order
        uint32_t words[10];

        // bits are indexed as if the parity bits are still there
        uint32_t get_bits(size_t start, size_t len) {
            assert(start + len < 300);
            assert((start % 30) + len <= 24);   // make sure range doesn't go into parity bits
            uint32_t res = 0;
            for(size_t i = 0; i < len; i++) {
                size_t bit_ind = start + i;
                size_t word_ind = bit_ind / 30;
                bit_ind %= 30;
                uint32_t bit = (words[word_ind] >> (23 - bit_ind)) & 1;
                res |= (bit << (len - 1 - i));
            }
            return res;
        }
    };

    struct Ephemeris {
        uint8_t IODE;   // IODE must match between subframes 2 and 3

        double mean_anomaly;
        double eccentricity;
        double semimajor_axis;
        double raan;
        double inclination;
        double perigee;

        double crs;
        double cuc;
        double cus;
        double cic;
        double cis;
        double crc;
    };

    // tracks a single satellite
    // should output a stream of satellite data frames
    class Channel {
    public:
        Channel(
            RadarDemo& demo,
            size_t index
        ) : 
            demo(demo),
            index(index),
            running_freq_error(1000),
            running_signal_lock(1000)
        {
            // start worker thread
            worker = std::thread(&Channel::process, this);
        }

        ~Channel() {
            should_stop = true;
            worker.join();
        }

        void acquire(
            double _sample_ptr,
            double _frequency_shift
        ) {
            if(!is_tracking.load(std::memory_order::acquire)) {
                std::cout << "Acquired signal from PRN " << (index + 1) << std::endl;
                sample_ptr = _sample_ptr;
                frequency_shift = _frequency_shift;
                phase_shift = 0;
                running_freq_error.clear();
                running_signal_lock.clear();
                last_signal_lock = _sample_ptr;
                is_tracking.store(true, std::memory_order::release);
            }
        }

        // should only emit samples after acquiring signal lock
        // emits std::nullopt after losing lock
        std::generator<std::optional<IQSample>> track() {
            // upsample PRN to match number of signal samples
            size_t rate = demo.source->get_rate();
            size_t amt = rate / 1000;

            std::array<double, PRN_LENGTH> code;
            for(size_t i = 0; i < PRN_LENGTH; i++) {
                code[i] = demo.PRN[index][i] ? 1 : -1;
            }

            std::optional<IQSample> prev_P = std::nullopt;
            while(true) {
                if(should_stop) {
                    co_yield std::nullopt;
                    continue;
                }

                if(!is_tracking.load(std::memory_order::acquire)) {
                    prev_P = std::nullopt;
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    continue;
                }

                // grab next millisecond of signal
                std::vector<IQSample> samples(amt);
                uint64_t start = sample_ptr;
                if(!demo.sample_ring.read(start, samples)) {
                    prev_P = std::nullopt;
                    sample_ptr += amt;
                    continue;
                }

                // correct sample frequency
                IQSample rot = std::polar(1.0, -phase_shift);
                IQSample inc = std::polar(1.0, -2.0 * std::numbers::pi * frequency_shift / rate);

                // correlate against PRN
                // early should correlate as if the signal is supposed to start earlier than expected
                // late should correlate as if the signal is supposed to start later than expected
                IQSample E{}, P{}, L{};
                auto chip = [&](double _ind) -> double {
                    int ind = static_cast<int>(_ind) + PRN_LENGTH;
                    if(ind >= PRN_LENGTH) ind -= PRN_LENGTH;
                    if(ind >= PRN_LENGTH) ind -= PRN_LENGTH;
                    return code[ind];
                };
                for(size_t i = 0; i < amt; i++) {
                    double c = (double(i) - (sample_ptr - std::floor(sample_ptr))) * PRN_LENGTH / amt;
                    IQSample x = samples[i] * rot;
                    rot *= inc;
                    E += x * chip(c + 0.5);
                    P += x * chip(c + 0.0);
                    L += x * chip(c - 0.5);
                }
                double e = std::abs(E);
                double l = std::abs(L);
                double slope = (l - e) / ((l + e) / 2.0);
                double dsamples = amt + slope * 0.1;
                sample_ptr += dsamples;
                double dt = dsamples / rate;    // around 1ms

                // phase correction
                phase_shift += 2.0 * std::numbers::pi * frequency_shift * dt;
                phase_shift = std::fmod(phase_shift, 2.0 * std::numbers::pi);

                // frequency correction
                double freq_error = 0;
                if(prev_P.has_value()) {
                    IQSample diff = P * std::conj(prev_P.value());
                    if(diff.real() != 0) {
                        double ang = std::atan(diff.imag() / diff.real());              // radians
                        freq_error = ang / (2.0 * std::numbers::pi * dt);               // hz
                    }
                }
                if(running_freq_error.has_avg() && std::abs(running_freq_error.get_avg()) < 5) {
                    if(P.real() != 0) {
                        double err = std::atan(P.imag() / P.real());
                        constexpr double T  = 0.001;          // update interval, s
                        constexpr double Bn = 18.0;           // loop bandwidth, Hz
                        constexpr double wn = Bn / 0.53;      // natural frequency, rad/s
                        phase_shift += std::numbers::sqrt2 * wn * T * err;
                        frequency_shift += wn * wn * T * err / (2.0 * std::numbers::pi);
                    }
                }
                else {
                    frequency_shift += freq_error * 0.005;
                }
                
                running_freq_error.insert(freq_error);
                running_signal_lock.insert(
                    (P.real() * P.real() - P.imag() * P.imag()) / 
                    (P.real() * P.real() + P.imag() * P.imag())
                );
                prev_P = P;

                // update signal lock
                std::optional<IQSample> retval = std::nullopt;
                static constexpr float LOCK_THRESHOLD = 0.7;
                if(running_signal_lock.has_avg() && running_signal_lock.get_avg() >= LOCK_THRESHOLD) {
                    last_signal_lock = start;
                    retval = P;
                }

                // see if we need to stop tracking this signal
                if((start - last_signal_lock) / rate > 10) {
                    is_tracking.store(false, std::memory_order::release);
                }

                if(true) {
                    demo.constellation.add_point(P, index);
                }

                co_yield retval;
            }
        }

        std::generator<std::optional<bool>> decode() {
            auto gen = track();
            auto samples = gen.begin();
            while(true) {
                std::vector<int> hist(20, 0);
                bool prev = false;
                int max_ind = -1;
                int max_val = 0;

                if(should_stop) {
                    goto reset;
                }

                // generate bit switching histogram
                for(int i = 0; i < 200; i++) {
                    std::optional<IQSample> s = *samples;
                    samples ++;
                    if(!s.has_value()) {
                        goto reset;
                    }
                    bool cur = s.value().real() > 0 ? true : false;
                    if(i != 0) {
                        if(cur != prev) {
                            hist[i % 20] ++;
                        }
                    }
                    prev = cur;
                }

                // find most common bit switch boundary
                for(int i = 0; i < 20; i++) {
                    if(hist[i] > max_val) {
                        max_val = hist[i];
                        max_ind = i;
                    }
                }
                if(max_ind == -1) {
                    goto reset;
                }

                // make sure every other boundary has 0 occurrences
                for(int i = 0; i < 20; i++) {
                    if(i != max_ind && hist[i] != 0) {
                        goto reset;
                    }
                }

                // burn samples to align bit boundary
                for(int i = 0; i < max_ind; i++) {
                    std::optional<IQSample> s = *samples;
                    samples ++;
                }

                // decode bits
                while(true) {
                    bool val;
                    for(int i = 0; i < 20; i++) {
                        std::optional<IQSample> s = *samples;
                        samples ++;
                        if(!s.has_value()) {
                            goto reset;
                        }
                        bool cur = s.value().real() > 0 ? true : false;
                        if(i == 0) val = cur;
                        if(val != cur) {
                            goto reset;
                        }
                    }
                    co_yield val;
                }
                
                // give invalid value on error
                reset: {
                    co_yield std::nullopt;
                }
            }
        }

        std::generator<std::optional<Subframe>> deframe() {
            auto gen = decode();
            auto bits = gen.begin();
            while(true) {
                static constexpr size_t DETECT_BIT_CNT = 900;
                std::array<bool, DETECT_BIT_CNT> bit_data;
                int preamble_ind = -1;
                bool inverted = false;
                static constexpr bool PREAMBLE[8] = {
                    1, 0, 0, 0, 1, 0, 1, 1
                };
                auto check_preamble = [&](int ind, bool invert) -> bool {
                    for(int i = 0; i < 8; i++) {
                        if(ind + i >= DETECT_BIT_CNT) break;
                        if(bit_data[ind + i] != (PREAMBLE[i] ^ invert)) return false;
                    }
                    return true;
                };
                auto find_preamble = [&](bool invert) -> void {
                    for(int i = 0; i < 300; i++) {
                        bool valid = true;
                        for(int j = i; j < DETECT_BIT_CNT; j += 300) {
                            if(!check_preamble(j, invert)) {
                                valid = false;
                            }
                        }
                        if(valid) {
                            preamble_ind = i;
                            inverted = invert;
                        }
                    }
                };

                if(should_stop) {
                    goto reset;
                }

                // gather a bunch of bits
                for(int i = 0; i < DETECT_BIT_CNT; i++) {
                    std::optional<bool> b = *bits;
                    bits ++;
                    if(!b.has_value()) {
                        goto reset;
                    }
                    bit_data[i] = b.value();
                }

                // find subframe preamble
                // it can either be normal or inverted
                find_preamble(true);
                find_preamble(false);
                if(preamble_ind == -1) {
                    goto reset;
                }

                // burn bits to align to next subframe
                for(int i = 0; i < preamble_ind; i++) {
                    std::optional<bool> b = *bits;
                    bits ++;
                    if(!b.has_value()) {
                        goto reset;
                    }
                }

                // decode subframes
                while(true) {
                    Subframe s;
                    for(int i = 0; i < 10; i++) {
                        s.words[i] = 0;
                        for(int j = 29; j >= 0; j--) {
                            std::optional<bool> b = *bits;
                            bits ++;
                            if(!b.has_value()) {
                                goto reset;
                            }
                            s.words[i] |= uint32_t(b.value() ^ inverted) << j;
                        }
                    }

                    // make sure subframe has proper preamble
                    for(int i = 0; i < 8; i++) {
                        if(((s.words[0] >> (29 - i)) & 1) != PREAMBLE[i]) {
                            goto reset;
                        }
                    }

                    // do parity checks
                    static constexpr uint32_t PARITY_MASKS[6] = {
                        0xBB1F3480, 0x5D8F9A40, 0xAEC7CD00,
                        0x5763E680, 0x6BB1F340, 0x8B7A89C0
                    };
                    bool D29 = false, D30 = false;
                    for(int i = 0; i < 10; i++) {
                        // recover source bits
                        if(D30) {
                            s.words[i] ^= 0x3FFFFFC0;
                        }

                        // checks
                        for(int j = 0; j < 6; j++) {
                            int c = __builtin_popcount(s.words[i] & PARITY_MASKS[j]);
                            if(PARITY_MASKS[j] & (1 << 31)) c ^= D29;
                            if(PARITY_MASKS[j] & (1 << 30)) c ^= D30;
                            if((c % 2) != ((s.words[i] >> (5 - j)) & 1)) {
                                goto reset;
                            }
                        }

                        D29 = s.words[i] & (1 << 1);
                        D30 = s.words[i] & (1 << 0);

                        // keep only data bits
                        s.words[i] = (s.words[i] >> 6) & 0x00FFFFFF;
                    }

                    co_yield s;
                }

                // give invalid value on error
                reset: {
                    co_yield std::nullopt;
                }
            }
        }

        void process() {
            auto t = deframe();
            auto it = t.begin();
            while(!should_stop) {
                std::optional<Subframe> sample = *it;
                if(index == 0) {
                    if(sample.has_value()) {
                        std::cout << "GOT SUBFRAME : \n";
                        for(int i = 0; i < 10; i++) {
                            std::cout << std::showbase << std::uppercase << std::internal 
                                    << std::setfill('0') << std::setw(10) 
                                    << std::hex << sample.value().words[i] << '\n';
                        }
                        std::cout << std::endl;
                    }
                    // std::cout << "SLOPE : " << slope << std::endl;
                    // std::cout << "P : " << P.real() << " " << P.imag() << std::endl;
                    // std::cout << "FREQ SHIFT : " << frequency_shift[index] << std::endl;
                    // std::cout << "PHASE SHIFT : " << phase_shift[index] << std::endl;
                }
                it ++;
            }
        }

    private:
        RadarDemo& demo;
        std::thread worker;

        // if true, all phases should start returning std::nullopt
        bool should_stop = false;

        // what PRN we are tracking
        size_t index;

        // whether or not we are actually tracking the PRN
        std::atomic<bool> is_tracking = false;

        // indicates the sample index at which the next PRN cycle should start
        double sample_ptr;

        // tracking parameters maintained in FLL and PLL
        double frequency_shift;
        double phase_shift;

        // used to determine whether we need to use FLL or PLL
        RollingAverage<double> running_freq_error;

        // used to determine whether or not we have a lock on the signal
        RollingAverage<double> running_signal_lock;

        // the last sample index we saw a signal lock
        double last_signal_lock;
    };
    friend class Channel;

public:
    RadarDemo(
        ui::UIContext& context,
        graphics::GraphicsDevice& device
    ) : ui::UINode(context),
        device(device),
        constellation(emplace_child<ConstellationDiagram>(context)),
        sample_ring(4'000'000)
    {
        constellation.set_anchor(glm::vec2(0), glm::vec2(1));
        constellation.set_margin_min(glm::vec2(5.0));
        constellation.set_margin_max(glm::vec2(5.0));
 
        // read in IQ sample file, from L1 C/A satellite
        if(true) {
            fs::path dat_path = "/home/steven/Documents/rf_data/2013_04_04_GNSS_SIGNAL_at_CTTC_SPAIN.dat";
            auto bytes = util::load_file(dat_path);
            source = new MockSampleSource(std::move(bytes));
            std::cout << "LOADED IQ SAMPLES" << std::endl;
        }

        // generate C/A codes for all PRN 1-32
        {
            PRN = std::vector(NR_PRNS, std::bitset<PRN_LENGTH>());
            for(int i = 0; i < NR_PRNS; i++) {
                std::bitset<10> G1, G2;
                for(int j = 0; j < 10; j++) {
                    G1[j] = 1;
                    G2[j] = 1;
                }
                int t1 = G2_PHASE_SELECTION[i].first - 1;
                int t2 = G2_PHASE_SELECTION[i].second - 1;
                for(int j = 0; j < PRN_LENGTH; j++) {
                    PRN[i][j] = G1[9] ^ G2[t1] ^ G2[t2];
                    bool b1 = G1[2] ^ G1[9];
                    bool b2 = G2[1] ^ G2[2] ^ G2[5] ^ G2[7] ^ G2[8] ^ G2[9];
                    G1 = (G1 << 1);
                    G2 = (G2 << 1);
                    G1[0] = b1;
                    G2[0] = b2;
                }
            }
            std::cout << "GENERATED PRN" << std::endl;
        }

        // launch worker threads
        sample_worker = std::thread(&RadarDemo::process_source, this);
        acquire_worker = std::thread(&RadarDemo::acquire_signal, this);
        for(int i = 0; i < NR_PRNS; i++) {
            channels.push_back(new Channel(*this, i));
        }
    }

    ~RadarDemo() {
        sample_ring.close();
        should_stop = true;
        sample_worker.join();
        acquire_worker.join();
        for(int i = 0; i < NR_PRNS; i++) {
            delete channels[i];
        }
    }

private:
    // pumps raw IQ packets from source into the ring
    void process_source() {
        std::array<IQSample, 4000> samples;
        size_t ptr = 0;
        while(!should_stop) {
            if(!source->poll(samples[ptr])) continue;
            if(++ ptr == samples.size()) {
                sample_ring.push(samples);
                ptr = 0;
            }
        }
    }

    // periodically tries to correlate signal with all PRNs
    void acquire_signal() {
        // upsample PRN to match number of signal samples
        size_t rate = source->get_rate();
        size_t amt = rate / 1000;
        std::vector<std::vector<IQSample>> up_PRN(NR_PRNS, std::vector<IQSample>(amt));
        for(int i = 0; i < NR_PRNS; i++) {
            for(int j = 0; j < amt; j++) {
                up_PRN[i][j] = PRN[i][j * PRN_LENGTH / amt] ? IQSample {1.0, 0.0} : IQSample {-1.0, 0.0};
            }
        }

        while(!should_stop) {
            FFT fft(amt);
            for(int i = 0; i < NR_PRNS && !should_stop; i++) {
                // grab millisecond of signal
                uint64_t start = (sample_ring.get_written() / amt) * amt;
                std::vector<IQSample> samples(amt);
                if(!sample_ring.read(start, samples)) {
                    continue;
                }

                // iterate over all doppler buckets and correlate with all shifts using FFT
                double max = -1;
                size_t max_ind;
                double max_shift;
                std::vector<IQSample> adjusted(amt);
                for(double f = -10000; f <= 10000 && !should_stop; f += 500) {
                    for(size_t j = 0; j < amt; j++) {
                        double ang = -2.0 * std::numbers::pi * j * f / rate;
                        adjusted[j] = samples[j] * IQSample { std::cos(ang), std::sin(ang) };
                    }
                    std::vector<IQSample> corr = fft.correlate(adjusted, up_PRN[i]);

                    double mean = 0;
                    for(size_t j = 0; j < amt; j++) {
                        mean += std::norm(corr[j]);
                    }
                    mean /= amt;

                    for(size_t j = 0; j < amt; j++) {
                        double mag = std::norm(corr[j]) / mean;
                        if(mag > max) {
                            max = mag;
                            max_ind = j;
                            max_shift = f;
                        }
                    }
                }
                
                // kick off tracking if we find something
                static constexpr float CORR_THRESHOLD = 20;
                if(max >= CORR_THRESHOLD) {
                    channels[i]->acquire(start + max_ind, max_shift);
                }
            }

            // sleep for a bit
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }

    void update_impl(float dt) override {
        // do nothing
    }

    graphics::GraphicsDevice& device;
    ConstellationDiagram& constellation;
    std::vector<std::bitset<PRN_LENGTH>> PRN;

    SampleSource* source;

    // pumps samples from the sample source to the ring
    std::thread sample_worker;
    Stream<IQSample> sample_ring;

    // periodically tries to correlate samples to all PRNs
    // if it finds a promising PRN, kicks of the corresponding tracking worker
    std::thread acquire_worker;

    bool should_stop = false;

    // a channel for each PRN
    std::vector<Channel*> channels;
};