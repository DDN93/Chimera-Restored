// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace Chimera::TextCalibration {
    // Pins a borrowed COM interface while a bounded owner cache may evict it.
    // before_release runs while the old object is alive and AFTER a replacement
    // is AddRef'ed. Use it to purge pointer-keyed caches if an evicted lease was
    // measured again during the draw. The callback must not throw.
    template<class T> class ScopedComReference final {
    public:
        using BeforeRelease=void (*)(T *,void *) noexcept;
        explicit ScopedComReference(T *value=nullptr,BeforeRelease before_release=nullptr,
                                    void *context=nullptr) noexcept:
            before_release_(before_release),context_(context){reset(value);}
        ~ScopedComReference(){reset();}
        ScopedComReference(const ScopedComReference &)=delete;
        ScopedComReference &operator=(const ScopedComReference &)=delete;
        ScopedComReference(ScopedComReference &&)=delete;
        ScopedComReference &operator=(ScopedComReference &&)=delete;
        T *get() const noexcept{return value_;}
        explicit operator bool() const noexcept{return value_!=nullptr;}
        void reset(T *next=nullptr) noexcept {
            if(next==value_)return;
            if(next)next->AddRef(); // Acquire new ownership BEFORE releasing old.
            auto *old=value_;value_=next;
            if(old){if(before_release_)before_release_(old,context_);old->Release();}
        }
    private:
        T *value_=nullptr;
        BeforeRelease before_release_=nullptr;
        void *context_=nullptr;
    };
}
