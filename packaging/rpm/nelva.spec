Name:           nelva
Version:        0.0.1
Release:        1%{?dist}
Summary:        Lightweight digital audio workstation
License:        MIT
URL:            https://github.com/Cynthefer/Nelva
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  alsa-lib-devel
BuildRequires:  libX11-devel
BuildRequires:  libXext-devel

%description
Nelva is a minimal, enterprise-grade digital audio workstation for Linux,
built directly on ALSA and X11 with no third-party runtime libraries.

%prep
%autosetup

%build
%make_build release

%install
install -Dm0755 build/nelva %{buildroot}%{_bindir}/nelva
install -Dm0644 packaging/nelva.desktop \
    %{buildroot}%{_datadir}/applications/nelva.desktop
install -Dm0644 packaging/nelva.png \
    %{buildroot}%{_datadir}/icons/hicolor/256x256/apps/nelva.png
install -Dm0644 packaging/nelva.1 \
    %{buildroot}%{_mandir}/man1/nelva.1
install -Dm0644 LICENSE \
    %{buildroot}%{_docdir}/nelva/LICENSE
install -Dm0644 README.md \
    %{buildroot}%{_docdir}/nelva/README.md
install -Dm0644 CHANGELOG.md \
    %{buildroot}%{_docdir}/nelva/CHANGELOG.md

%files
%license LICENSE
%doc README.md CHANGELOG.md
%{_bindir}/nelva
%{_datadir}/applications/nelva.desktop
%{_datadir}/icons/hicolor/256x256/apps/nelva.png
%{_mandir}/man1/nelva.1*

%changelog
* Fri Nov 27 2026 Ntando Khanyile <cynthefer@gmail.com> - 0.0.1-1
- Initial release