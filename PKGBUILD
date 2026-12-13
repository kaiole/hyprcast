# Maintainer: kaiole <https://github.com/kaiole>

# Builds the main branch from GitHub, not the directory this file is in.
#
# The overlay and the example themes only. The plugin has to be built again
# for every Hyprland update, which a package cannot ask for: hyprpm builds it
# (hyprpm.toml). Nothing in this package depends on the Hyprland version.

pkgname=hyprcast-git
pkgver=r0
pkgrel=1
pkgdesc='Shows keystrokes on screen in Hyprland: the overlay'
arch=('x86_64')
url='https://github.com/kaiole/hyprcast'
license=('MIT')
depends=(
  'layer-shell-qt'
  'libxkbcommon'
  'qt6-base'
  'qt6-declarative'
  'tomlplusplus'
)
makedepends=('cmake' 'git' 'ninja')
provides=('hyprcast')
conflicts=('hyprcast')
source=("hyprcast::git+$url.git")
sha256sums=('SKIP')

pkgver() {
  cd hyprcast
  printf 'r%s.%s' "$(git rev-list --count HEAD)" "$(git rev-parse --short=7 HEAD)"
}

build() {
  cd hyprcast
  # The release preset is what the README builds; it writes to build/release.
  # Fully disconnected: toml++ is the system copy, so nothing is downloaded.
  cmake --preset release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_TESTING=OFF \
    -DHYPRCAST_BUILD_PLUGIN=OFF \
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  cmake --build --preset release
}

package() {
  cd hyprcast
  DESTDIR="$pkgdir" cmake --install build/release
  install -Dm644 LICENSE "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
}
