Name:       harbour-sailgram
Summary:    Telegram client for Sailfish OS
Version:    0.3.37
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
BuildRequires:  pkgconfig(Qt5Multimedia)
BuildRequires:  desktop-file-utils

# Bundled TDLib (private library)
%define __provides_exclude_from ^(%{_datadir}/%{name}/(lib|QtContacts)/.*|/usr/lib64/nemo-transferengine/plugins/sharing/libsailgramshareplugin\\.so)$
%define __requires_exclude ^(libtdjson|librlottie)\\.so.*$

%description
Sailgram is a Telegram client for Sailfish OS built on TDLib, the official
Telegram library. It supports authentication (phone code, 2FA, QR), chats,
groups, channels, media messages, stickers, polls, contacts, search,
notifications and more.

%prep
if [ "$(cat VERSION 2>/dev/null)" != "%{version}" ]; then
  echo "VERSION mismatch: file='$(cat VERSION 2>/dev/null)' spec=%{version}" >&2
  exit 1
fi
%setup -q -n %{name}-%{version}

%build
# The SDK build runs inside the source tree, so make would happily reuse
# object files from an earlier version (main.o embeds APP_VERSION). Drop them
# to guarantee the binary always reports the version in VERSION.
rm -f *.o moc_*.cpp moc_*.h
rm -f daemon-build/*.o daemon-build/moc_*.cpp daemon-build/moc_*.h
%qmake5
%make_build
mkdir -p daemon-build
cd daemon-build
qmake -qt=5 ../sailgramd.pro
%make_build
cd ..
mkdir -p shareplugin-build
cd shareplugin-build
qmake -qt=5 ../shareplugin/shareplugin.pro
%make_build
cd ..

%install
%qmake5_install

cd daemon-build
make install INSTALL_ROOT=%{buildroot}
cd ..
cd shareplugin-build
make install INSTALL_ROOT=%{buildroot}
cd ..

# Share UI QML (loaded out-of-process by the Sailfish sharing dialog)
install -Dpm0644 sharing/SailgramShare.qml %{buildroot}%{_datadir}/%{name}/sharing/SailgramShare.qml

# systemd user unit + D-Bus activation + sailjail permission
install -Dpm0644 packaging/sailgramd.service %{buildroot}/usr/lib/systemd/user/sailgramd.service
install -Dpm0644 packaging/org.hensip.sailgram.service %{buildroot}%{_datadir}/dbus-1/services/org.hensip.sailgram.service
install -Dpm0644 packaging/SailgramDaemon.permission %{buildroot}/etc/sailjail/permissions/SailgramDaemon.permission

desktop-file-install --delete-original       \
  --dir %{buildroot}%{_datadir}/applications             \
   %{buildroot}%{_datadir}/applications/*.desktop

# Bundle TDLib + rlottie shared libraries (installed into the target by scripts)
mkdir -p %{buildroot}%{_datadir}/%{name}/lib
cp -a %{_libdir}/libtdjson.so* %{buildroot}%{_datadir}/%{name}/lib/
cp -a %{_libdir}/librlottie.so* %{buildroot}%{_datadir}/%{name}/lib/
%{__strip} --strip-unneeded %{buildroot}%{_datadir}/%{name}/lib/libtdjson.so* || :
%{__strip} --strip-unneeded %{buildroot}%{_datadir}/%{name}/lib/librlottie.so* || :

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_bindir}/sailgramd
/usr/lib64/nemo-transferengine/plugins/sharing/libsailgramshareplugin.so
/usr/lib/systemd/user/sailgramd.service
%{_datadir}/dbus-1/services/org.hensip.sailgram.service
/etc/sailjail/permissions/SailgramDaemon.permission
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/86x86/apps/%{name}.png
%{_datadir}/icons/hicolor/108x108/apps/%{name}.png
%{_datadir}/icons/hicolor/128x128/apps/%{name}.png
%{_datadir}/icons/hicolor/172x172/apps/%{name}.png
%{_datadir}/icons/hicolor/256x256/apps/%{name}.png

%post
if [ -d /home/defaultuser ]; then
  mkdir -p /home/defaultuser/.config/systemd/user/default.target.wants
  ln -sf /usr/lib/systemd/user/sailgramd.service \
    /home/defaultuser/.config/systemd/user/default.target.wants/sailgramd.service
  chown -R defaultuser:defaultuser /home/defaultuser/.config/systemd/user
  # Best effort: make the new unit known to the running user manager.
  runuser -u defaultuser -- env XDG_RUNTIME_DIR=/run/user/100000 \
    DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/100000/dbus/user_bus_socket \
    systemctl --user daemon-reload >/dev/null 2>&1 || :
  runuser -u defaultuser -- env XDG_RUNTIME_DIR=/run/user/100000 \
    DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/100000/dbus/user_bus_socket \
    systemctl --user start sailgramd.service >/dev/null 2>&1 || :
fi

%postun
if [ "$1" = "0" ] && [ -d /home/defaultuser ]; then
  rm -f /home/defaultuser/.config/systemd/user/default.target.wants/sailgramd.service
fi
