// md-plugintest's test areas: each runs when its MD_<NAME>_TEST variable is set (value: the variable's), returns the exit code
#pragma once
#include "MdProcessor.h"

namespace mnm::plugin::md::test {

struct TestEnv {
    MdProcessor& proc;   // prepared at rate / block, the OS (argv[1]) loaded
    double rate;
    int block;
    int argc;
    char** argv;
};

int mdSeqTest(TestEnv& env, const char* value);
int mdLfoXTest(TestEnv& env, const char* value);
int mdGndXTest(TestEnv& env, const char* value);
int mdSeqViewTest(TestEnv& env, const char* value);
int mdSoakTest(TestEnv& env, const char* value);
int mdRecTest(TestEnv& env, const char* value);
int mdSongedTest(TestEnv& env, const char* value);
int mdGroupTest(TestEnv& env, const char* value);
int mdGridTest(TestEnv& env, const char* value);
int mdEditTest(TestEnv& env, const char* value);
int mdMixerTest(TestEnv& env, const char* value);
int mdArrowTest(TestEnv& env, const char* value);
int mdFourTest(TestEnv& env, const char* value);
int mdMidiTest(TestEnv& env, const char* value);
int mdCtrTest(TestEnv& env, const char* value);
int mdOscheckTest(TestEnv& env, const char* value);
int mdSyncTest(TestEnv& env, const char* value);
int mdSceneTest(TestEnv& env, const char* value);
int mdRateTest(TestEnv& env, const char* value);
int mdParityTest(TestEnv& env, const char* value);
int mdXtraTest(TestEnv& env, const char* value);
int mdXtra2Test(TestEnv& env, const char* value);
int mdPoolTest(TestEnv& env, const char* value);
int mdSeqXTest(TestEnv& env, const char* value);
int mdTonalScan(TestEnv& env, const char* value);
int mdEditXTest(TestEnv& env, const char* value);
int mdManual(TestEnv& env, const char* folder);   // MD_MANUAL=<folder>: the manual's figures
int mdDemoSeq(TestEnv& env);
int mdDemoDub(TestEnv& env);
int mdDemoReel(TestEnv& env, int which);   // MD_DEMO=reel / reel2
int mdToolsTest(TestEnv& env, const char* value);
int mdInputTest(TestEnv& env, const char* value);
int mdTickTest(TestEnv& env, const char* value);
int mdStripTest(TestEnv& env, const char* value);
int mdBench(TestEnv& env, const char* value);
int mdDemo(TestEnv& env, const char* value);    // MD_DEMO=footwork: a demo beat rendered to the output file   // MD_BENCH: timing, not a check

} // namespace mnm::plugin::md::test
