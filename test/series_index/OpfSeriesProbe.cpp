// Reads OPF files named on the command line with the firmware's real ContentOpfParser and prints
// "<file>\t<series>\t<index or ->" per file, so the series test can check real EPUB metadata.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "ContentOpfParser.h"
#include "Epub/BookMetadataCache.h"

int main(int argc, char** argv) {
  for (int i = 1; i < argc; ++i) {
    std::ifstream in(argv[i], std::ios::binary);
    const std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    ContentOpfParser parser("", "", xml.size(), nullptr, true);
    // In metadata-only mode the parser stops early once the metadata block is done and reports a short write; that is
    // success on the device too. Only a write of zero bytes is a parse failure.
    if (!parser.setup() || parser.write(reinterpret_cast<const uint8_t*>(xml.data()), xml.size()) == 0) {
      std::printf("%s\tPARSE_FAILED\t-\n", argv[i]);
      continue;
    }
    if (parser.seriesIndex.has_value()) {
      std::printf("%s\t%s\t%g\n", argv[i], parser.series.c_str(), static_cast<double>(*parser.seriesIndex));
    } else {
      std::printf("%s\t%s\t-\n", argv[i], parser.series.c_str());
    }
  }
  return 0;
}
