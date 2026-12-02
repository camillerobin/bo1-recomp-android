// Kernel imports Call of Duty: Black Ops brings that the earlier titles did
// not (docs/BO1-BRINGUP.md): the pool allocator, the keyed hash and the
// random bytes its multiplayer's network keys are made of, and the two WSA
// event calls beside WSACreateEvent. Each is the console's behaviour as its
// documentation gives it; none is title-specific, so the other titles,
// which do not import them, are unaffected.
#include <ppc_recomp_shared.h>
#include "kernel.h"
#include "objects.h"
#include "sha.h"
#include "../guest.h"
#include "../log.h"

#include <cstring>
#include <random>
#include <mutex>

using namespace kernel;

// ExAllocatePool(size), ExAllocatePoolWithTag(size, tag) and
// ExAllocatePoolTypeWithTag(size, tag, type): pool memory from the guest
// heap, 16-byte aligned as the console's pool is; ExFreePool(address).
PPC_FUNC(__imp__ExAllocatePool)            { ctx.r3.u64 = kernel::AllocateGuest(std::max<uint32_t>(ctx.r3.u32, 1), 16); }
PPC_FUNC(__imp__ExAllocatePoolWithTag)     { ctx.r3.u64 = kernel::AllocateGuest(std::max<uint32_t>(ctx.r3.u32, 1), 16); }
PPC_FUNC(__imp__ExAllocatePoolTypeWithTag) { ctx.r3.u64 = kernel::AllocateGuest(std::max<uint32_t>(ctx.r3.u32, 1), 16); }
PPC_FUNC(__imp__ExFreePool)                { if (ctx.r3.u32) kernel::FreeGuest(ctx.r3.u32); ctx.r3.u64 = 0; }

// XeCryptRandom(bytes, size): random bytes.
PPC_FUNC(__imp__XeCryptRandom)
{
    static std::mutex lock;
    static std::mt19937_64 generator{ std::random_device{}() };
    uint8_t* bytes = GuestPtr<uint8_t>(ctx.r3.u32);
    const uint32_t size = ctx.r4.u32;
    if (bytes)
    {
        std::lock_guard g(lock);
        for (uint32_t i = 0; i < size; i++) bytes[i] = uint8_t(generator());
    }
    ctx.r3.u64 = 0;
}

namespace
{
    // XECRYPT_HMACSHA_STATE: two XECRYPT_SHA_STATEs, the inner hash's and
    // the outer's, each the count, the running hash and the unfinished block.
    struct GuestSha1 { be32 count; be32 state[5]; uint8_t buffer[64]; };
    struct GuestHmacSha { GuestSha1 inner, outer; };
    static_assert(sizeof(GuestHmacSha) == 176);

    sha::Sha1 Load(const GuestSha1& g)
    {
        sha::Sha1 h;
        h.count = g.count;
        for (size_t i = 0; i < 5; i++) h.state[i] = g.state[i];
        std::memcpy(h.buffer, g.buffer, sizeof h.buffer);
        return h;
    }
    void Store(GuestSha1& g, const sha::Sha1& h)
    {
        g.count = h.count;
        for (size_t i = 0; i < 5; i++) g.state[i] = h.state[i];
        std::memcpy(g.buffer, h.buffer, sizeof h.buffer);
    }
}

// XeCryptHmacShaInit(state, key, keySize)
PPC_FUNC(__imp__XeCryptHmacShaInit)
{
    auto* state = GuestPtr<GuestHmacSha>(ctx.r3.u32);
    const uint8_t* key = GuestPtr<uint8_t>(ctx.r4.u32);
    uint32_t keySize = ctx.r5.u32;
    if (!state) return;
    uint8_t block[64] = {};
    if (key && keySize > 64)
    {
        sha::Sha1 k; sha::Init(k); sha::Update(k, key, keySize);
        uint8_t digest[sha::kSha512Size]; sha::Final(k, digest);
        std::memcpy(block, digest, sha::kSha1Size);
    }
    else if (key)
        std::memcpy(block, key, keySize);
    uint8_t pad[64];
    sha::Sha1 inner; sha::Init(inner);
    for (int i = 0; i < 64; i++) pad[i] = block[i] ^ 0x36;
    sha::Update(inner, pad, 64);
    sha::Sha1 outer; sha::Init(outer);
    for (int i = 0; i < 64; i++) pad[i] = block[i] ^ 0x5C;
    sha::Update(outer, pad, 64);
    Store(state->inner, inner);
    Store(state->outer, outer);
}

// XeCryptHmacShaUpdate(state, bytes, size)
PPC_FUNC(__imp__XeCryptHmacShaUpdate)
{
    auto* state = GuestPtr<GuestHmacSha>(ctx.r3.u32);
    const uint8_t* bytes = GuestPtr<uint8_t>(ctx.r4.u32);
    if (!state || (!bytes && ctx.r5.u32)) return;
    sha::Sha1 inner = Load(state->inner);
    sha::Update(inner, bytes, ctx.r5.u32);
    Store(state->inner, inner);
}

// XeCryptHmacShaFinal(state, digest, size)
PPC_FUNC(__imp__XeCryptHmacShaFinal)
{
    auto* state = GuestPtr<GuestHmacSha>(ctx.r3.u32);
    if (!state) return;
    uint8_t digest[sha::kSha512Size];
    sha::Sha1 inner = Load(state->inner);
    sha::Final(inner, digest);
    sha::Sha1 outer = Load(state->outer);
    sha::Update(outer, digest, sha::kSha1Size);
    sha::Final(outer, digest);
    if (auto* out = GuestPtr<uint8_t>(ctx.r4.u32)) std::memcpy(out, digest, std::min<uint32_t>(ctx.r5.u32, sha::kSha1Size));
}

// WSACloseEvent(event) and WSAResetEvent(event), for the events
// WSACreateEvent makes (net.cpp): TRUE on success.
PPC_FUNC(__imp__NetDll_WSACloseEvent)
{
    ctx.r3.u64 = kernel::CloseHandle(ctx.r3.u32) ? 1 : 0;
}

PPC_FUNC(__imp__NetDll_WSAResetEvent)
{
    if (auto event = kernel::LookupHandleAs<kernel::Event>(ctx.r3.u32))
    {
        event->Reset();
        ctx.r3.u64 = 1;
        return;
    }
    ctx.r3.u64 = 0;
}
