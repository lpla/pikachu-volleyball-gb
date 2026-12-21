import { PACKET_BYTES } from './layout.mjs';

// Convert signed PCM to four bits. Estimate amplitude by percentile so one unusually high
// peak cannot quiet the whole track. Effects need enough headroom for wave_isr to add
// packed samples without carrying into the neighboring nibble.
export function encodeWave(samples, effect) {
  const magnitude = Int16Array.from(samples, (x) => Math.min(32767, Math.abs(x))).sort();
  const centre = effect ? 4 : 7.5;
  const peak = magnitude[Math.floor(samples.length * (effect ? 0.996 : 0.997))];
  const gain = centre / Math.max(1, peak);
  const packets = Math.ceil(samples.length / (2 * PACKET_BYTES));
  const result = Buffer.alloc(packets * PACKET_BYTES, effect ? 0x44 : 0x88);

  // Higher digital values drive the DAC lower. Invert polarity and feed part of the
  // rounding error back into the next sample.
  let residual = 0;
  function quantize(sample) {
    const demand = Math.max(0, Math.min(centre * 2, centre - sample * gain));
    const adjusted = demand + 0.32 * residual;
    const value = Math.round(adjusted);
    residual = adjusted - value;
    return value;
  }
  for (let i = 0; i < samples.length; i += 2) {
    const first = quantize(samples[i]);
    const second = quantize(samples[i + 1] ?? 0);
    result[i >> 1] = (first << 4) | second;
  }
  return result;
}
