#!/usr/bin/env bash
# Builds Peek's decoder (part "media"): FFmpeg with only what the players need, LGPL parts only, no network, one file.
# Run it in an MSYS2 UCRT64 shell with gcc, make, nasm and diffutils:  tools/media/build.sh <FFmpeg source> <empty build folder>
set -e; export GIT_DIR=/nowhere   # or FFmpeg would take the version of the repository around it
src=$(cd "$1" && pwd); mkdir -p "$2"; cd "$2"
list() { local o=""; for x in $2; do o="$o --enable-$1=$x"; done; echo "$o"; }
"$src/configure" --arch=x86_64 --target-os=mingw64 --disable-everything --disable-autodetect --disable-doc --disable-debug --disable-network \
  --disable-ffplay --disable-ffprobe --enable-ffmpeg --enable-static --disable-shared --enable-small --enable-w32threads \
  --enable-mediafoundation --enable-d3d11va --extra-cflags="-ffile-prefix-map=$src/=" --extra-ldflags="-static -static-libgcc" --pkg-config-flags=--static \
  $(list demuxer "mov matroska avi mpegts mpegps mpegvideo flv asf hevc h264 m4v rm ogg wav w64 aiff caf au amr amrnb amrwb aac ac3 eac3 dts dtshd truehd ape tta wv tak mpc mpc8 mp3 flac dsf voc") \
  $(list decoder "hevc h264 mpeg4 msmpeg4v1 msmpeg4v2 msmpeg4v3 mpeg1video mpeg2video h263 h263i flv wmv1 wmv2 wmv3 vc1 vp6 vp6f vp8 vp9 mjpeg mjpegb prores dvvideo cinepak svq1 svq3 rv10 rv20 rv30 rv40 theora huffyuv ffv1 qtrle rawvideo") \
  $(list decoder "aac aac_latm mp2 mp3 ac3 eac3 dca truehd mlp opus vorbis flac alac amrnb amrwb ape tta wavpack tak mpc7 mpc8 cook ra_144 ra_288 sipr atrac3 wmav1 wmav2 wmapro wmalossless wmavoice nellymoser speex gsm gsm_ms dsd_lsbf dsd_msbf dsd_lsbf_planar dsd_msbf_planar") \
  $(list decoder "pcm_u8 pcm_s8 pcm_s16le pcm_s16be pcm_s24le pcm_s24be pcm_s32le pcm_s32be pcm_f32le pcm_f32be pcm_f64le pcm_alaw pcm_mulaw pcm_bluray pcm_dvd adpcm_ms adpcm_ima_wav adpcm_ima_qt adpcm_swf adpcm_yamaha") \
  $(list hwaccel "hevc_d3d11va hevc_d3d11va2 h264_d3d11va h264_d3d11va2 mpeg2_d3d11va mpeg2_d3d11va2 vc1_d3d11va vc1_d3d11va2 wmv3_d3d11va wmv3_d3d11va2 vp9_d3d11va vp9_d3d11va2") \
  $(list parser "hevc h264 mpeg4video mpegvideo mpegaudio aac aac_latm ac3 dca mlp opus vorbis flac h263 vc1 vp8 vp9 mjpeg rv34 cook sipr amr tak") \
  $(list encoder "h264_mf aac pcm_s16le rawvideo") $(list muxer "mp4 wav rawvideo null") $(list bsf "aac_adtstoasc h264_mp4toannexb hevc_mp4toannexb extract_extradata vp9_superframe_split mpeg4_unpack_bframes") \
  $(list protocol "file pipe") $(list filter "scale format fps yadif transpose hflip vflip rotate aresample aformat atrim trim setpts asetpts null anull hwdownload tonemap") > configure.txt 2>&1 || { tail -20 configure.txt; exit 1; }
grep -E "^License" configure.txt
make -j"${JOBS:-2}" ffmpeg.exe > make.txt 2>&1 || { grep -m5 -iE "error" make.txt; exit 1; }
strip -s ffmpeg.exe -o media.exe; ls -la media.exe
