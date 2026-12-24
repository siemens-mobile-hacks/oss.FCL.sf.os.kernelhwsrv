#ifndef NKERN_TICKPERIOD_H
#define NKERN_TICKPERIOD_H

#ifdef NK_TICK_NUMERATOR_US
namespace tick_ratio {
	inline TInt round_up(TUint32 us) {
		TInt64 scaled = TInt64(us) * NK_TICK_DENOMINATOR;
		return TInt((scaled + NK_TICK_NUMERATOR_US - 1) / NK_TICK_NUMERATOR_US);
	}

	inline TInt nearest(TInt us, TInt previous, TInt& rounding) {
		TInt64 target = TInt64(us) * NK_TICK_DENOMINATOR - previous;
		TInt ticks = TInt((target + NK_TICK_NUMERATOR_US / 2) / NK_TICK_NUMERATOR_US);
		rounding = TInt(TInt64(ticks) * NK_TICK_NUMERATOR_US - target);
		return ticks;
	}

	inline TInt elapsed_us(TInt ticks, TInt rounding) {
		TInt64 elapsed = TInt64(ticks) * NK_TICK_NUMERATOR_US + rounding;
		if (elapsed < 0)
			elapsed -= NK_TICK_DENOMINATOR - 1;
		return TInt(elapsed / NK_TICK_DENOMINATOR);
	}

	// A relative delay must not end early: count the current frame as passed and add the half frame by which
	// nearest() can advance the deadline.
	inline TUint32 delay_offset_us(TInt ticks, TInt rounding) {
		TInt64 elapsed = TInt64(ticks + 1) * NK_TICK_NUMERATOR_US + rounding + NK_TICK_NUMERATOR_US / 2;
		return TUint32((elapsed + NK_TICK_DENOMINATOR - 1) / NK_TICK_DENOMINATOR);
	}

	inline TInt system_ticks(TInt ticks, TInt rounding, TInt period_us) {
		// Invert nearest(): a deadline exactly half a frame away belongs to the later frame.
		TInt64 elapsed = TInt64(ticks) * NK_TICK_NUMERATOR_US + rounding;
		return TInt((elapsed + (NK_TICK_NUMERATOR_US - 1) / 2) / (period_us * NK_TICK_DENOMINATOR));
	}
}
#endif

#endif
