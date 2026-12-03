{
  description = "SSH agent multiplexer";

  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/release-26.11";
    flake-parts.url = "github:hercules-ci/flake-parts";
  };

  outputs = {
    self,
    flake-parts,
    nixpkgs,
    ...
  } @ inputs:
    flake-parts.lib.mkFlake {inherit inputs;} {
      systems = ["aarch64-darwin" "aarch64-linux" "x86_64-darwin" "x86_64-linux"];
      perSystem = {
        config,
        pkgs,
        system,
        ...
      }: let
        pkgs = import nixpkgs {
          inherit system;
        };

        ver = "0.1.0";
        buildTools = with pkgs; [cmake ninja];
        dependencies = with pkgs; [boost range-v3];

        setupEnv =
          if pkgs.stdenv.isDarwin
          then ''
            if [[ -d /Applications/Xcode.app ]]; then
              export DEVELOPER_DIR="/Applications/Xcode.app/Contents/Developer"
              export SDKROOT="$DEVELOPER_DIR/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
              export PATH="$DEVELOPER_DIR/usr/bin:$DEVELOPER_DIR/Toolchains/XcodeDefault.xctoolchain/usr/bin:$PATH"
            elif [[ -d /Library/Developer/CommandLineTools ]]; then
              export DEVELOPER_DIR="/Library/Developer/CommandLineTools"
              export SDKROOT="$DEVELOPER_DIR/SDKs/MacOSX.sdk"
              export PATH="$DEVELOPER_DIR/usr/bin:$PATH"
            fi
          ''
          else "";
      in {
        packages.default = pkgs.stdenv.mkDerivation {
          pname = "agent-multiplexer";
          version = ver;
          src = pkgs.lib.cleanSource ./.;
          nativeBuildInputs = buildTools;
          buildInputs = dependencies;
          cmakeFlags = ["-G" "Ninja" "-DCMAKE_BUILD_TYPE=MinSizeRel"];
          preConfigure = setupEnv;
          installPhase = "cmake --install . --prefix=$out";
        };
        devShells.default = pkgs.mkShell {
          name = "am";
          packages =
            buildTools
            ++ dependencies
            ++ pkgs.lib.optionals pkgs.stdenv.isLinux [
              pkgs.gdb
            ];
          shellHook = setupEnv;
        };
      };
    };
}
