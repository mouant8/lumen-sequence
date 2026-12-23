FFmpeg bundled with Lumen Sequence
===================================

ffmpeg.exe in this folder is an unmodified copy of FFmpeg, a separate program
that Lumen Sequence launches via CLI to encode movies (H.264, H.265, ProRes, WebM VP9).
It is not statically or dynamically linked into LumenSequence.exe and is not
covered by the MIT license of Lumen Sequence.

Version      FFmpeg 9.1-full_build-www.gyan.dev (built with gcc 16.2.0, MSYS2)
Distribution Windows x64, static, GPL (--enable-gpl --enable-version3)
Source Build Gyan.FFmpeg (GyanD/codexffmpeg) / WinGet Gyan.FFmpeg 9.1
License      GNU General Public License version 3 (see FFMPEG_LICENSE.txt).
             FFmpeg is licensed under the LGPL/GPL; this build includes GPL
             components such as libx264 and libx265, so the build as a whole is GPLv3.
SHA-256      3AB4A9C404504EBFF6662D6A48661DB952F88EE7FB7D5949A711CAD7A763B2CF

Source code
  FFmpeg upstream source:
    https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
    https://github.com/FFmpeg/FFmpeg/tree/n9.1
  Gyan.FFmpeg packaging and build scripts:
    https://www.gyan.dev/ffmpeg/builds/
    https://github.com/GyanD/codexffmpeg/releases

  Under GPLv3 Section 6, the corresponding source code for this FFmpeg binary
  is available from the upstream links above, or on request via
  https://github.com/mouant8/lumen-sequence/issues for at least three years
  after distribution of this release.

You can replace ffmpeg.exe with any other FFmpeg build: Lumen Sequence uses the
ffmpeg.exe next to its executable, or any ffmpeg.exe selected in the export dialog.

FFmpeg is a trademark of Fabrice Bellard, originator of the FFmpeg project.
