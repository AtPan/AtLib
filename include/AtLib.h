/**
 * @mainpage AtLib Manual
 *
 * Welcome to AtLib! For licensing, AtLib uses the MIT license. For detailed information,
 * please see LICENSE included with the source code.
 *
 * - Building
 *   To build, simply run the `make` command in the root directory of the project.
 *   A debug and a release build will be built (libatlib_debug.so.1.2.3 and libatlib.so.1.2.3 respectively).
 *   These can be used directly, albeit doing so is quite cumbersome.
 *
 * - Installing
 *   To install to `/usr/lib/`, run `make install`. When running `make install`, 
 *   a new directory (.atlib) is made in the user's home directory. A symbolic
 *   link is made for both debug and release builds.
 *
 *   A symbolic link is then made from these new links and placed in `/usr/lib/`.
 *   These links are renamed to be `libat_debug.so` and `libat.so`. AtLib will now be able to be linked
 *   in your GCC projects by adding `-lat_debug` or `-lat` to your compilation commands.
 *
 * - Linking AtLib in Debug Mode
 *   When linking to AtLib's debug build, your compilation MUST include the following tags:
 *   - `-fsanitize=leak`
 *   - `-fsanitize=undefined`
 *   - `-fstack-protector-all`
 *
 *   AtLib's debug build is built using these tags, which links it against the respective glibc modules.
 *   If your project's compilation does not include these tags, AtLib will fail to link against glibc's
 *   modules and your compilation will fail.
 *
 * - Using AtLib
 *   To use AtLib, you can use whatever is made available to you in the header files (and thus these docs) :)
 *
 *   When using AtLib's debug build, there are many built-in assertions and hard-crashes. These exist to immediately
 *   alert you to potentially dangerous memory bugs! Other, less dangerous bugs, will be alerted to you through
 *   `stderr` messages (Hope to move these to a log file soon!). If these are unacceptable, then no worries! These
 *   checks do not exist in release mode, which you can use safely.
 *
 */

#ifndef ATLIB_H
#define ATLIB_H

#include <AtLib/memory.h>

#endif
