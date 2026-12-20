#include <brotli/decode.h>
#include <brotli/encode.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static std::vector<uint8_t> make_http_json_corpus(size_t target_bytes) {
  static constexpr const char kRecord[] =
      "{\"id\":123456,\"service\":\"gateway\",\"route\":\"/v1/users/profile\","
      "\"status\":200,\"headers\":{\"content-type\":\"application/json\","
      "\"cache-control\":\"public, max-age=60\",\"vary\":\"Accept-Encoding\"},"
      "\"payload\":\"The quick brown fox jumps over the lazy dog 0123456789\"},\n";
  const size_t rec_len = std::strlen(kRecord);
  std::vector<uint8_t> out;
  out.reserve(target_bytes + rec_len);
  while (out.size() < target_bytes) {
    out.insert(out.end(), kRecord, kRecord + rec_len);
  }
  out.resize(target_bytes);
  return out;
}

static void run_bench_level(const char* label, int quality,
                            const std::vector<uint8_t>& input, int iters) {
  const size_t max_out = BrotliEncoderMaxCompressedSize(input.size());
  std::vector<uint8_t> compressed(max_out);
  std::vector<uint8_t> restored(input.size());

  // Warmup + correctness check
  size_t comp_size = compressed.size();
  if (!BrotliEncoderCompress(quality, 16, BROTLI_MODE_TEXT, input.size(),
                             input.data(), &comp_size, compressed.data())) {
    std::fprintf(stderr, "compress failed for q=%d\n", quality);
    std::exit(1);
  }
  size_t dec_size = restored.size();
  if (BrotliDecoderDecompress(comp_size, compressed.data(), &dec_size,
                              restored.data()) != BROTLI_DECODER_RESULT_SUCCESS ||
      dec_size != input.size() ||
      std::memcmp(restored.data(), input.data(), input.size()) != 0) {
    std::fprintf(stderr, "roundtrip mismatch for q=%d\n", quality);
    std::exit(1);
  }

  auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < iters; ++i) {
    comp_size = compressed.size();
    if (!BrotliEncoderCompress(quality, 16, BROTLI_MODE_TEXT, input.size(),
                               input.data(), &comp_size, compressed.data())) {
      std::exit(1);
    }
  }
  auto t1 = std::chrono::steady_clock::now();
  const double enc_s = std::chrono::duration<double>(t1 - t0).count();
  const double enc_mbps = (static_cast<double>(input.size()) * iters) / (1024.0 * 1024.0 * enc_s);

  auto d0 = std::chrono::steady_clock::now();
  for (int i = 0; i < iters; ++i) {
    dec_size = restored.size();
    if (BrotliDecoderDecompress(comp_size, compressed.data(), &dec_size,
                                restored.data()) != BROTLI_DECODER_RESULT_SUCCESS) {
      std::exit(1);
    }
  }
  auto d1 = std::chrono::steady_clock::now();
  const double dec_s = std::chrono::duration<double>(d1 - d0).count();
  const double dec_mbps = (static_cast<double>(input.size()) * iters) / (1024.0 * 1024.0 * dec_s);

  std::printf("%-10s q=%-2d  comp=%6zuB (%.2f%%)  enc=%7.1f MiB/s  dec=%7.1f MiB/s\n",
              label, quality, comp_size,
              100.0 * static_cast<double>(comp_size) / static_cast<double>(input.size()),
              enc_mbps, dec_mbps);
}

int main(int argc, char** argv) {
  const char* label = argc > 1 ? argv[1] : "brotli";
  const bool check_safety = argc > 2 && std::strcmp(argv[2], "--check-safety") == 0;
  // Overflow & fail-closed API boundary checks (upstream v1.2.1 segfaults on null input/output)
  if (BrotliEncoderMaxCompressedSize(static_cast<size_t>(-1)) != 0) {
    std::fprintf(stderr, "overflow check failed!\n");
    return 1;
  }
  if (check_safety) {
    size_t zero = 16;
    if (BrotliEncoderCompress(0, 16, BROTLI_MODE_GENERIC, 16, nullptr, &zero, nullptr)) {
      std::fprintf(stderr, "null input check failed!\n");
      return 1;
    }
    if (BrotliDecoderDecompress(16, nullptr, &zero, nullptr) != BROTLI_DECODER_RESULT_ERROR) {
      std::fprintf(stderr, "null decode check failed!\n");
      return 1;
    }
  }

  const auto corpus = make_http_json_corpus(256 * 1024);
  run_bench_level(label, 0, corpus, 400);
  run_bench_level(label, 4, corpus, 150);
  run_bench_level(label, 6, corpus, 80);
  return 0;
}
