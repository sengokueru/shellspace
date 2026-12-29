// プラグインを直接リンクして、DSPの頑健性を確かめる。
// VST3ラッパーを通さないので、問題が自分のコードにあるのかラッパー側かを切り分けられる。
//
//   ShellSpaceDspTest.exe

#include "../Source/PluginProcessor.h"

#include <iostream>
#include <iomanip>
#include <cmath>

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what, const juce::String& detail = {})
    {
        std::cout << (ok ? "  [OK]   " : "  [FAIL] ") << what;
        if (detail.isNotEmpty())
            std::cout << "  -- " << detail;
        std::cout << std::endl;
        if (! ok)
            ++failures;
    }

    void setNorm (ShellSpaceProcessor& p, const juce::String& id, float v)
    {
        if (auto* param = p.apvts.getParameter (id))
            param->setValueNotifyingHost (v);
    }

    struct Stats { float peak = 0.0f; bool finite = true; };

    Stats scan (const juce::AudioBuffer<float>& b)
    {
        Stats s;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float v = b.getSample (ch, i);
                if (! std::isfinite (v)) s.finite = false;
                s.peak = juce::jmax (s.peak, std::abs (v));
            }
        return s;
    }

    /** juce::dsp::Convolution はIRをバックグラウンドスレッドで読む。
        待たずに処理を始めると空のIRで畳み込まれて完全な無音になる。
        無音を流しながら読み込み完了を待つ。 */
    void warmUp (ShellSpaceProcessor& p, double sr, int blockSize)
    {
        const int numCh = juce::jmax (1, p.getTotalNumOutputChannels());
        juce::AudioBuffer<float> silence (numCh, blockSize);
        juce::MidiBuffer midi;

        const int blocksPer100ms = juce::jmax (1, (int) (sr * 0.1 / blockSize));

        for (int pass = 0; pass < 20; ++pass)
        {
            juce::Thread::sleep (100);

            for (int b = 0; b < blocksPer100ms; ++b)
            {
                silence.clear();
                p.processBlock (silence, midi);
            }
        }
        p.reset();
    }

    /** BODYだけ鳴らす設定にする */
    void configureBodyOnly (ShellSpaceProcessor& p)
    {
        setNorm (p, "dry",        0.0f);           // -60dB
        setNorm (p, "spaceLevel", 0.0f);           // -60dB
        setNorm (p, "bodyLevel",  60.0f / 72.0f);  // 0dB
        setNorm (p, "bodyType",   0.0f);           // Kick
        setNorm (p, "bodyTune",   0.5f);           // 0半音
        setNorm (p, "hpf",        0.0f);
        setNorm (p, "out",        0.5f);           // 0dB
    }

    /** SPACEだけ鳴らす設定にする。True Stereo の経路を通すために追加。 */
    void configureSpaceOnly (ShellSpaceProcessor& p, bool trueStereo)
    {
        setNorm (p, "dry",        0.0f);           // -60dB
        setNorm (p, "bodyLevel",  0.0f);           // -60dB
        setNorm (p, "spaceLevel", 60.0f / 72.0f);  // 0dB
        setNorm (p, "spaceType",  1.0f);           // Hall Drum
        setNorm (p, "spacePre",   0.0f);           // 0ms
        setNorm (p, "trueStereo", trueStereo ? 1.0f : 0.0f);
        setNorm (p, "hpf",        0.0f);
        setNorm (p, "out",        0.5f);           // 0dB
    }

    /** インパルスを入れて1秒ぶんのピークを測る */
    Stats runImpulse (ShellSpaceProcessor& p, int numCh, double sr, int blockSize)
    {
        juce::AudioBuffer<float> block (numCh, blockSize);
        juce::MidiBuffer midi;
        Stats total;

        for (int b = 0; b < (int) (sr / blockSize); ++b)
        {
            block.clear();
            if (b == 0)
                for (int ch = 0; ch < numCh; ++ch)
                    block.setSample (ch, 0, 1.0f);

            p.processBlock (block, midi);

            const auto s = scan (block);
            total.peak = juce::jmax (total.peak, s.peak);
            total.finite = total.finite && s.finite;
        }
        return total;
    }
}

#include "regression_tests.h"

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    runRegressionTests();
    runAutomationStress();

    constexpr double sr = 48000.0;
    constexpr int prepared = 512;
    constexpr int chunks = 8;
    constexpr int bigSize = prepared * chunks;

    juce::MidiBuffer midi;

    // ---- 1. prepareToPlay より大きいブロックで呼ぶ --------------------------
    std::cout << "== ブロック長超過 (" << prepared << " で prepare して "
              << bigSize << " で呼ぶ) ==" << std::endl;

    juce::AudioBuffer<float> refBuf (2, bigSize);
    juce::AudioBuffer<float> bigBuf (2, bigSize);

    {
        // 基準: 小ブロックで8回に分けて処理
        ShellSpaceProcessor proc;
        proc.prepareToPlay (sr, prepared);
        configureBodyOnly (proc);
        warmUp (proc, sr, prepared);

        refBuf.clear();
        for (int ch = 0; ch < 2; ++ch)
            refBuf.setSample (ch, 0, 1.0f);

        for (int c = 0; c < chunks; ++c)
        {
            juce::AudioBuffer<float> sub (refBuf.getArrayOfWritePointers(), 2,
                                          c * prepared, prepared);
            proc.processBlock (sub, midi);
        }
    }

    {
        // 比較: 同じ入力を1回の大ブロックで処理
        ShellSpaceProcessor proc;
        proc.prepareToPlay (sr, prepared);
        configureBodyOnly (proc);
        warmUp (proc, sr, prepared);

        bigBuf.clear();
        for (int ch = 0; ch < 2; ++ch)
            bigBuf.setSample (ch, 0, 1.0f);

        proc.processBlock (bigBuf, midi);   // 分割処理していないとここで壊れる
    }

    const auto refStats = scan (refBuf);
    const auto bigStats = scan (bigBuf);

    float maxDiff = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < bigSize; ++i)
            maxDiff = juce::jmax (maxDiff,
                                  std::abs (refBuf.getSample (ch, i) - bigBuf.getSample (ch, i)));

    std::cout << "  小ブロック8回: peak=" << std::fixed << std::setprecision (6) << refStats.peak
              << "   大ブロック1回: peak=" << bigStats.peak << std::endl;
    std::cout << "  最大差: " << std::scientific << maxDiff << std::endl;

    check (bigStats.finite && refStats.finite, "NaN/Infが出ない");
    check (bigStats.peak > 0.0001f, "大ブロックでも出力がある");
    check (maxDiff < 1.0e-6f, "分割処理の結果が小ブロック処理と一致する",
           "maxDiff=" + juce::String (maxDiff, 9));

    // ---- 2. 別のサンプルレート ---------------------------------------------
    for (double rate : { 44100.0, 96000.0 })
    {
        std::cout << "\n== " << (int) rate << " Hz ==" << std::endl;

        ShellSpaceProcessor proc;
        proc.prepareToPlay (rate, prepared);
        configureBodyOnly (proc);
        warmUp (proc, rate, prepared);

        juce::AudioBuffer<float> block (2, prepared);
        Stats total;

        for (int b = 0; b < (int) (rate / prepared); ++b)
        {
            block.clear();
            if (b == 0)
                for (int ch = 0; ch < 2; ++ch)
                    block.setSample (ch, 0, 1.0f);

            proc.processBlock (block, midi);

            const auto s = scan (block);
            total.peak = juce::jmax (total.peak, s.peak);
            total.finite = total.finite && s.finite;
        }

        std::cout << "  peak=" << std::fixed << std::setprecision (6) << total.peak << std::endl;
        check (total.finite, juce::String ((int) rate) + "Hz でNaN/Infが出ない");
        check (total.peak > 0.001f, juce::String ((int) rate) + "Hz でも音が出る");
    }

    // ---- 3. モノラル --------------------------------------------------------
    std::cout << "\n== モノラル (1in/1out) ==" << std::endl;
    {
        ShellSpaceProcessor proc;

        juce::AudioProcessor::BusesLayout mono;
        mono.inputBuses .add (juce::AudioChannelSet::mono());
        mono.outputBuses.add (juce::AudioChannelSet::mono());

        const bool accepted = proc.setBusesLayout (mono);
        check (accepted, "モノラル構成を受け付ける");

        if (accepted)
        {
            proc.prepareToPlay (sr, prepared);
            configureBodyOnly (proc);
            warmUp (proc, sr, prepared);

            juce::AudioBuffer<float> block (1, prepared);
            Stats total;

            for (int b = 0; b < (int) (sr / prepared); ++b)
            {
                block.clear();
                if (b == 0)
                    block.setSample (0, 0, 1.0f);

                proc.processBlock (block, midi);

                const auto s = scan (block);
                total.peak = juce::jmax (total.peak, s.peak);
                total.finite = total.finite && s.finite;
            }

            std::cout << "  peak=" << std::fixed << std::setprecision (6) << total.peak << std::endl;
            check (total.finite, "モノラルでNaN/Infが出ない");
            check (total.peak > 0.001f, "モノラルでも音が出る");
        }
    }

    // ---- 4. SPACE と True Stereo -------------------------------------------
    // True Stereo は 4ch IR を spaceConvL/R に読む。通常ステレオ用の spaceConv は
    // 読み込まれないので、その経路に落ちると「IRの無い畳み込み」を通ることになる。
    // パラメータ変更は triggerAsyncUpdate 経由でメッセージスレッドに投げられる。
    // このテストはメッセージループを回さないので、変更を反映させるには
    // 「設定してから prepareToPlay」の順にする必要がある
    // (prepareToPlay は reloadBodyIR/reloadSpaceIR を直接呼ぶ)。
    std::cout << "\n== SPACE (通常ステレオ) ==" << std::endl;
    {
        ShellSpaceProcessor proc;
        configureSpaceOnly (proc, false);
        proc.prepareToPlay (sr, prepared);
        warmUp (proc, sr, prepared);

        const auto s = runImpulse (proc, 2, sr, prepared);
        std::cout << "  peak=" << std::fixed << std::setprecision (6) << s.peak << std::endl;
        check (s.finite, "通常ステレオでNaN/Infが出ない");
        check (s.peak > 0.001f, "通常ステレオで音が出る");
    }

    std::cout << "\n== SPACE (True Stereo / ステレオ) ==" << std::endl;
    {
        ShellSpaceProcessor proc;
        configureSpaceOnly (proc, true);
        proc.prepareToPlay (sr, prepared);
        warmUp (proc, sr, prepared);

        const auto s = runImpulse (proc, 2, sr, prepared);
        std::cout << "  peak=" << std::fixed << std::setprecision (6) << s.peak << std::endl;
        check (s.finite, "True StereoでNaN/Infが出ない");
        check (s.peak > 0.001f, "True Stereoで音が出る");
    }

    std::cout << "\n== SPACE (True Stereo / モノラル) ==" << std::endl;
    {
        ShellSpaceProcessor proc;

        juce::AudioProcessor::BusesLayout mono;
        mono.inputBuses .add (juce::AudioChannelSet::mono());
        mono.outputBuses.add (juce::AudioChannelSet::mono());

        if (proc.setBusesLayout (mono))
        {
            configureSpaceOnly (proc, true);
            proc.prepareToPlay (sr, prepared);
            warmUp (proc, sr, prepared);

            const auto s = runImpulse (proc, 1, sr, prepared);
            std::cout << "  peak=" << std::fixed << std::setprecision (6) << s.peak << std::endl;

            check (s.finite, "モノ+True StereoでNaN/Infが出ない");
            check (s.peak > 0.001f, "モノ+True Stereoで残響が出る");

            // 素通しだと入力インパルス(1.0)がほぼそのまま出る。
            // 残響なら畳み込みで拡散してピークはずっと小さくなる。
            check (s.peak < 0.5f,
                   "モノ+True Stereo で入力が素通しになっていない",
                   "peak=" + juce::String (s.peak, 4));
        }
    }

    std::cout << "\n== プリセット: キャビ前 / キャビ済みの分離 ==" << std::endl;
    {
        ShellSpaceProcessor names;
        // 保存済みプロジェクトは番号で覚えているので、既存の位置が動いたら失敗にする
        check (names.getProgramName (4) == "DI: Guitar Cab" && names.getProgramName (5) == "DI: Bass Cab"
                   && names.getProgramName (8) == "Body + Hall", "既存プリセットの番号が変わっていない");

        for (int program : { 4, 5, 9, 10 })
        {
            ShellSpaceProcessor proc;
            proc.setCurrentProgram (program);
            proc.prepareToPlay (sr, prepared);
            warmUp (proc, sr, prepared);

            // 1発のインパルスを入れて、最初の5ms(直接音とキャビ)と残り(ホール)に分けて測る
            const int early = (int) (sr * 0.005);
            juce::MidiBuffer midi;
            double direct = 0.0, tail = 0.0;
            float first = 0.0f, smear = 0.0f;
            for (int n = 0; n < (int) (sr * 2.0); n += prepared)
            {
                juce::AudioBuffer<float> b (2, prepared);
                b.clear();
                if (n == 0) { b.setSample (0, 0, 1.0f); b.setSample (1, 0, 1.0f); }
                proc.processBlock (b, midi);
                for (int i = 0; i < prepared; ++i)
                {
                    const float v = b.getSample (0, i);
                    if (n + i == 0) first = v;
                    else if (n + i < early) smear = std::max (smear, std::abs (v));
                    (n + i < early ? direct : tail) += (double) v * v;
                }
            }
            const auto name = proc.getProgramName (program);
            const double ratio = 10.0 * std::log10 ((tail + 1e-20) / (direct + 1e-20));
            std::cout << "  " << name << ": first=" << first << " smear=" << smear
                      << " tail/direct=" << ratio << " dB" << std::endl;

            if (program < 9)
                check (smear > 0.001f && first < 0.9f, name + " はキャビが掛かり原音が漏れない");
            else
            {
                check (std::abs (first - 1.0f) < 0.001f && smear < 1e-6f,
                       name + " は原音にキャビを重ねない");
                check (tail > 1e-8, name + " はホールが鳴る");
            }
        }
    }

    std::cout << "\n================================" << std::endl;
    std::cout << (failures == 0 ? "ALL PASSED" : juce::String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
