# On-device gallery tools

Players can skip this page. [Select a local ISO in the launcher](../../README.md#play-on-your-handheld).

The checked-in scripts contain no game files. The native launcher submits the path after Giants disc verification. Android runs a lower-priority child process with an app-private Python environment extracted from the signed APK. Only the game data and output previews are on shared storage. See [Gallery.java](../../android/src/org/arkeyan/launcher/Gallery.java), [extract.py](extract.py) and [disc.py](disc.py).

The worker reuses the desktop geometry, equipment rules, texture decoder, hat renderer and poses. [giants_animation.py](giants_animation.py) evaluates Giants spline tracks with NumPy. The desktop tools retain their SciPy and Soulstruct reference path. The portable decoder was checked against all 67 reference idle animations.

## Building

Follow the [launcher build guide](../../GIANTS.md#build-the-launcher). The packager runs [build.sh](build.sh). The first build downloads the archives listed in [dependencies.sha256](dependencies.sha256) into a local build directory and verifies their SHA-256 digests. Players do not download these tools separately. The FFmpeg cross-build requires Make and the Android NDK. Set `GALLERY_DEPS` to an absolute directory to reuse the downloaded archives.

To run synthetic archive and animation checks from the repository root, use Python 3 with NumPy and initialize the Forge submodule.

```sh
python3 tests/giants_gallery_test.py
```

On a test device, verify that selecting a local ISO starts both jobs, that reopening after interruption resumes at the unfinished batch, and that a complete gallery skips reconstruction. The renderer checks in `tests/giants_{portal,equipment,wardrobe,motion}_test.cpp` accept the generated `launcher-cache/portal` directory. Keep all reference output local.

## Components and notices

- [CPython 3.13.16](https://github.com/python/cpython/tree/v3.13.16) from [Chaquopy’s Android target](https://repo.maven.apache.org/maven2/com/chaquo/python/target/3.13.16-0/), plus [NumPy, Pillow, OpenBLAS, libjpeg and libgfortran wheels](https://chaquo.com/pypi-13.1/). The APK’s `assets/gallery.zip` retains package notices under `lib/python3.13/site-packages`, additional licenses under `licenses` and the Android NDK notice. See also the [Python license](licenses/python-license.txt), [GCC Runtime Library Exception](licenses/COPYING.RUNTIME) and [GPLv3](licenses/COPYING3).
- [FFmpeg 7.1.3](https://ffmpeg.org/releases/ffmpeg-7.1.3.tar.xz) runs as a separate executable for the local sound effects, voices and ambient loops. The unmodified source archive accompanies the release. [audio.sh](audio.sh) contains the exact cross-compile flags. The APK includes the LGPL 2.1 text in `assets/gallery.zip`. Run the script from the unpacked source directory with `ANDROID_NDK_HOME` set. Replace the built `ffmpeg` there and rerun the packager to use a modified build. Keep your own signing key for updates.
- The XDVDFS constants come from [Arkeyan Forge](../../LICENSE-FORGE). See the [Forge notices](../../FORGE_NOTICES.md) and [launcher notices](../../THIRD_PARTY_NOTICES.md).
