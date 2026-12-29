// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/version.hpp"

namespace adaptive_json5
{
  /**
   * @brief Return the version and build options the linked library was compiled with.
   * @par Requirements
   * J5-093.
   * @note Compiled into the library, so it reports the library's build even when a consumer
   * compiles against headers from another build.
   * @par ID SWU-COMMON-004
   */
  version_info library_version() noexcept
  {
    return c_header_version;
  }
} // namespace adaptive_json5
