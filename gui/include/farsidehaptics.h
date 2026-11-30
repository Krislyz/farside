// Farside: the PS5's haptics as rumble, for a controller that cannot play them as they are.
//
// The haptics are sound for the DualSense's two coils, left and right, and only a DualSense on a cable
// takes sound. Any other controller, and a DualSense over Bluetooth, gets rumble instead: how strong
// each side moves.
#ifndef FARSIDE_HAPTICS_H
#define FARSIDE_HAPTICS_H

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Farside {

// How strong each side should rumble for one frame of haptics, 0 to 65535 for each side.
//
// buf holds 16-bit samples, left and right in turn. A side's strength is twice the mean size of its
// samples, times / over (the "rumble haptics intensity" setting). A side at or under `least` is still:
// the coils hum a little all the time. A side that moves gets 512 at least, because some controllers
// drop the low 9 bits.
//
// The two sides stay apart. chiaki-ng gave both sides the stronger of the two, so a tap on the left
// shook the whole controller.
inline void hapticRumble(const uint8_t *buf, size_t buf_size, unsigned times, unsigned over, unsigned least, uint16_t &left, uint16_t &right)
{
	left = right = 0;
	const size_t count = buf_size / 4;
	if(!count || !over)
		return;
	uint64_t sum[2] = { 0, 0 };
	for(size_t i = 0; i < count; i++)
		for(int side = 0; side < 2; side++)
		{
			int16_t sample;
			memcpy(&sample, buf + i * 4 + side * 2, sizeof(sample));
			sum[side] += (uint64_t)(sample < 0 ? -(int)sample : (int)sample) * 2;
		}
	uint16_t *out[2] = { &left, &right };
	for(int side = 0; side < 2; side++)
	{
		uint64_t strength = sum[side] / count;
		if(strength <= least)
			continue;
		strength = strength * times / over;
		*out[side] = (uint16_t)(strength > 65535 ? 65535 : strength < 512 ? 512 : strength);
	}
}

// 0 = pass, otherwise the number of the first failing check (90 to 93).
inline int selfTestHaptics()
{
	// A frame of 30 samples for each side, as the PS5 sends them: every sample of a side the same size.
	auto frame = [](int16_t left_size, int16_t right_size, uint8_t *buf) {
		for(int i = 0; i < 30; i++)
		{
			const int16_t l = (int16_t)(i % 2 ? -left_size : left_size), r = (int16_t)(i % 2 ? -right_size : right_size);
			memcpy(buf + i * 4, &l, 2);
			memcpy(buf + i * 4 + 2, &r, 2);
		}
	};
	uint8_t buf[120];
	uint16_t left = 1, right = 1;
	// 90: the left side alone moves: the right side stays still.
	frame(8000, 0, buf);
	hapticRumble(buf, sizeof(buf), 1, 1, 100, left, right);
	if(left != 16000 || right != 0)
		return 90;
	// 91: both sides, the right one half as strong: it rumbles half as strong.
	frame(8000, 4000, buf);
	hapticRumble(buf, sizeof(buf), 1, 1, 100, left, right);
	if(left != 16000 || right != 8000)
		return 91;
	// 92: the hum of still coils is no rumble.
	frame(40, 50, buf);
	hapticRumble(buf, sizeof(buf), 5, 1, 100, left, right);
	if(left != 0 || right != 0)
		return 92;
	// 93: the intensity setting: 5 times stops at the most there is, a fifth of little is still 512.
	frame(30000, 200, buf);
	hapticRumble(buf, sizeof(buf), 5, 1, 100, left, right);
	if(left != 65535 || right != 2000)
		return 93;
	hapticRumble(buf, sizeof(buf), 1, 5, 100, left, right);
	if(left != 12000 || right != 512)
		return 93;
	return 0;
}

} // namespace Farside

#endif
