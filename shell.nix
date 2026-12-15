{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  name = "hakon-os-dev";

  packages = with pkgs; [
    nasm
    gnumake
    qemu
    gdb
    xorriso
    mtools
    limine
    wget
    curl
    gnutar
    xz
  ];

  shellHook = ''
    if [ -d "$PWD/toolchain/package/bin" ]; then
      export PATH="$PWD/toolchain/package/bin:$PATH"
    fi
    echo "Hakon dev shell ready"
  '';
}