// kick_table.hpp — the android client's kick/disconnect-reason enum,
// auto-derived from libroblox.so 2.750.2046 by restart-disassembly of the
// registration region (0x1E09F00..0x1E0B400).
//
// the registration pattern (one entry per kick reason):
//   mov dword ptr [rip+X], <id>      <- the enum value
//   lea rdi, [rip+Y], <name string>  <- the enum name
//   call registrar@0x1B0EB7A
//
// full derivation in examples/anticheat_kicks_2.750.txt history / the repo
// this header ships from. IDs will drift between client builds.
#pragma once
#include <cstdint>

namespace AndroidAc {
    enum KickReason : uint32_t {
        NetworkInternal        = 0x127,
        NetworkSend            = 0x128,
        NetworkTimeout         = 0x129,
        NetworkMisbehavior     = 0x12a,
        NetworkSecurity        = 0x12b,
        ReplacementReady       = 0x12c,
        ServerEmpty            = 0x12d,
        PhantomFreeze          = 0x12e,
        AndroidAnticheatKick   = 0x12f,   // the anticheat kick
        AndroidEmulatorKick    = 0x130,   // emulator detection
        AndroidRootedKick      = 0x131,   // rooted-device detection
        ScreentimeLockoutKick  = 0x132,
        DisconnectionNotification = 0x133,
        DisconnectVerboselyModeratedGame = 0x134,
        DisconnectCollaboratorNotAgeVerified = 0x135,
        DisconnectCollaboratorTrustedConnectionsRequired = 0x136,
        DisconnectCollaboratorOwnerActionRequired = 0x137,
        DisconnectCollaboratorTooManyCollaborators = 0x138,
        DisconnectCollaboratorUnknownError = 0x139,
        DisconnectCollaboratorRequestedEviction = 0x13a,
        DisconnectCollaboratorTrustedConnectionsRequiredPC = 0x13b,
        DisconnectRemoteAttestationUnsupported = 0x13c,
        DisconnectRemoteAttestationGeneralFailure = 0x13d,
        DisconnectRemoteAttestationTimeout = 0x13e,
        DisconnectRemoteAttestationOSOutOfDate = 0x13f,
        DisconnectRemoteAttestationBootValidationFailure = 0x140,
        PlacelaunchErrors      = 0x141,
        PlacelaunchDisabled    = 0x200,
        PlacelaunchError       = 0x203,
        PlacelaunchGameEnded   = 0x204,
        PlacelaunchGameFull    = 0x205,
        PlacelaunchUserLeft    = 0x206,
        PlacelaunchRestricted  = 0x20a,
        PlacelaunchUnauthorized = 0x20b,
    };

    inline const char* name(uint32_t id) {
        switch (id) {
            case NetworkInternal: return "NetworkInternal";
            case NetworkSend: return "NetworkSend";
            case NetworkTimeout: return "NetworkTimeout";
            case NetworkMisbehavior: return "NetworkMisbehavior";
            case NetworkSecurity: return "NetworkSecurity";
            case AndroidAnticheatKick: return "AndroidAnticheatKick";
            case AndroidEmulatorKick: return "AndroidEmulatorKick";
            case AndroidRootedKick: return "AndroidRootedKick";
            case ScreentimeLockoutKick: return "ScreentimeLockoutKick";
            case DisconnectionNotification: return "DisconnectionNotification";
            case DisconnectRemoteAttestationUnsupported: return "RemoteAttestationUnsupported";
            case DisconnectRemoteAttestationBootValidationFailure: return "RemoteAttestationBootValidationFailure";
            case PlacelaunchGameFull: return "PlacelaunchGameFull";
            case PlacelaunchUnauthorized: return "PlacelaunchUnauthorized";
            default: return "unknown";
        }
    }
}
