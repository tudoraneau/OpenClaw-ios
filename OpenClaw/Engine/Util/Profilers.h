// Modifications for iOS platform by Felix Tudoran (c) 2026
// These changes apply only to the iOS adaptation.
// Original code from the OpenClaw project: https://github.com/pjasicek/OpenClaw
// The original project is licensed under GPL-3.0 license.
// This file may be distributed under the same terms as the original project.

#ifndef __PROFILERS_H__
#define __PROFILERS_H__

#include <stdint.h>
#include <string>

class CPU_PROFILER
{
public:
    CPU_PROFILER(std::string tag = "");
    ~CPU_PROFILER();

private:
    uint64_t m_StartingTime;
    std::string m_Tag;
};

class MEMORY_PROFILER
{
public:
    MEMORY_PROFILER(std::string tag = "");
    ~MEMORY_PROFILER();

private:
    std::string m_Tag;
    int32_t m_StartingMemory;
};

#endif