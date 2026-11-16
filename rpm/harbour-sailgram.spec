Name:       harbour-sailgram
Summary:    Telegram client for Sailfish OS
Version:    0.1.0
Release:    1
License:    GPL-3.0-or-later
URL:        https://github.com/protongit/harbour-sailgram
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5 >= 0.10.9
BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  desktop-file-utils

# Bundled TDLib (private library)
%define __provides_exclude_from ^%{_datadir}/%{name}/lib/.*$
%define __requires_exclude ^libtdjson\\.so.*$

%description
Sailgram is a Telegram client for Sailfish OS built on TDLib, the official
Telegram library. It supports authentication (phone code, 2FA, QR), chats,
groups, channels, media messages, stickers, polls, contacts, search,
notifications and more.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5
%make_build

%install
%qmake5_install

desktop-file-install --delete-original       \
  --dir %{buildroot}%{_datadir}/applications             \
   %{buildroot}%{_datadir}/applications/*.desktop

# Bundle TDLib shared library (installed into the target by scripts/build-tdlib.sh)
mkdir -p %{buildroot}%{_datadir}/%{name}/lib
cp -a %{_libdir}/libtdjson.so* %{buildroot}%{_datadir}/%{name}/lib/
%{__strip} --strip-unneeded %{buildroot}%{_datadir}/%{name}/lib/libtdjson.so* || :

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/86x86/apps/%{name}.png
%{_datadir}/icons/hicolor/108x108/apps/%{name}.png
%{_datadir}/icons/hicolor/128x128/apps/%{name}.png
%{_datadir}/icons/hicolor/172x172/apps/%{name}.png
%{_datadir}/icons/hicolor/256x256/apps/%{name}.png
