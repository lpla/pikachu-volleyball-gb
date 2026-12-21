import { PACKET_BYTES } from './layout.mjs';

// Convert signed PCM to four bits. Estimate amplitude by percentile so one unusually high
// peak cannot quiet the whole track. Effects need enough headroom for wave_isr to add
// packed samples without carrying into the neighboring nibble.
export function encodeWave(samples, mode) {
  const effect = mode !== 'music';
  const mixing = mode === 'mixed';
  // Several voices have a DC offset of about 700 signed PCM units.
  // Remove it before measuring the peak so a quiet tail stays centred.
  const bias = effect ? samples.reduce((sum, s) => sum + s, 0) / samples.length : 0;
  const magnitude = Float64Array.from(samples, (x) => Math.abs(x - bias)).sort();
  const peak = magnitude[Math.floor(samples.length * (effect ? 0.996 : 0.997))];
  const gain = (mixing ? 4 : 7.5) / Math.max(1, peak);
  // A zero input must map to an integer. Centring at 7.5 makes the
  // error feedback alternate 7 and 8, a tone at half the sample rate.
  const centre = mixing ? 4 : 8;
  const maximum = mixing ? 8 : 15;
  const packets = Math.ceil(samples.length / (2 * PACKET_BYTES));
  const result = Buffer.alloc(packets * PACKET_BYTES, mixing ? 0x44 : 0x88);

  // Higher digital values drive the DAC lower. Invert polarity and feed part of the
  // rounding error back into the next sample.
  let residual = 0;
  function quantize(sample) {
    const demand = Math.max(0, Math.min(maximum, centre - (sample - bias) * gain));
    const adjusted = demand + 0.32 * residual;
    const value = Math.round(adjusted);
    residual = adjusted - value;
    return value;
  }
  for (let i = 0; i < samples.length; i += 2) {
    const first = quantize(samples[i]);
    const second = quantize(samples[i + 1] ?? bias);
    result[i >> 1] = (first << 4) | second;
  }
  return result;
}
