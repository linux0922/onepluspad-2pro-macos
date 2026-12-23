// SPDX-License-Identifier: BSD-2-Clause-Patent
// Stand-in for AppleARMPlatform, AppleIISController and AppleAudioClockLibs (scripts/kc-build.py "stands_in_for"): IOMobileGraphicsFamily and the kexts it
// needs (IOAVFamily, AppleM2ScalerCSCDriver, IODARTFamily) link against them, but they are Apple SoC drivers this platform does not
// have (ArmDTPlatform publishes the devices), and the source-built kernel's larger __TEXT covers AppleARMPlatform's in the
// collection (AppleAudioClockLibs' too). The kept kexts only look up optional platform functions and type-check providers, so the stand-in gives them
// what an absent function or a provider of another class gives: no function, and classes no object belongs to.
#include <IOKit/IOService.h>
#include <IOKit/IODeviceTreeSupport.h>
#include <libkern/c++/OSSymbol.h>
#include <libkern/c++/OSData.h>

class AppleARMIODevice : public IOService {
    OSDeclareDefaultStructors(AppleARMIODevice)
};
OSDefineMetaClassAndStructors(AppleARMIODevice, IOService)

class AppleARMIISDevice : public IOService {
    OSDeclareDefaultStructors(AppleARMIISDevice)
};
OSDefineMetaClassAndStructors(AppleARMIISDevice, IOService)

class AppleARMFunction : public OSObject {
public:
    static AppleARMFunction *withProvider(IORegistryEntry *, const char *);
    static AppleARMFunction *withProvider(IORegistryEntry *, const OSSymbol *);
    static void registerFunctionParent(IOService *, IOService *);
};

AppleARMFunction *AppleARMFunction::withProvider(IORegistryEntry *, const char *) {return nullptr;}
AppleARMFunction *AppleARMFunction::withProvider(IORegistryEntry *, const OSSymbol *) {return nullptr;}
void AppleARMFunction::registerFunctionParent(IOService *, IOService *) {}

// IOAVFamily's audio clock domain for a pair of clock identifiers: there is no audio hardware, so no synchronous domain.
namespace AppleAudioClock {
struct Utility {
    static uint64_t getSynchronousClockDomain(uint64_t, uint64_t);
    static uint32_t getUSBAudioAlignment();
};
uint64_t Utility::getSynchronousClockDomain(uint64_t, uint64_t) {return 0;}

// AppleAudioClockLibs (26C62), Utility::getUSBAudioAlignment: absent property -> 0,
// uint32 property zero -> 1, nonzero -> 2. The property is immutable in the device tree.
uint32_t Utility::getUSBAudioAlignment()
{
    IORegistryEntry *audio = IORegistryEntry::fromPath("/product/audio", gIODTPlane);
    if (!audio)
        return 0;
    OSObject *property = audio->copyProperty("usb-uses-audio-clock");
    audio->release();
    OSData *data = OSDynamicCast(OSData, property);
    const void *bytes = data ? data->getBytesNoCopy(0, sizeof(uint32_t)) : nullptr;
    uint32_t mode = 0;
    if (bytes) {
        uint32_t value;
        memcpy(&value, bytes, sizeof(value));
        mode = value ? 2 : 1;
    }
    if (property)
        property->release();
    return mode;
}

}

// The platform function names the kept kexts pass to callPlatformFunction: nothing implements them here.
extern "C" {
const OSSymbol *gAppleARMFunctionCall;
const OSSymbol *gAppleARMPEFindCoproviderKey;
}

namespace {
struct Symbols {
    Symbols()
    {
        gAppleARMFunctionCall = OSSymbol::withCStringNoCopy("AppleARMFunctionCall");
        gAppleARMPEFindCoproviderKey = OSSymbol::withCStringNoCopy("AppleARMPEFindCoprovider");
    }
} gSymbols;   // OSKext::start runs the constructors before any kext that lists this one as a library starts
}
