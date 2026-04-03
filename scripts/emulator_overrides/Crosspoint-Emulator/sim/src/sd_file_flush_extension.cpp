#include "SdFat.h"
#include "sim_spi_bus.h"

void FsFile::flush() {
  SpiBusGuard guard;
  if (fp_) {
    fflush(fp_);
  }
}
