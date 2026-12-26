#include <string>
#include <iostream>
// Only used by check.ps1. This process has no installation or network code.
int main(int argc, char **argv) {
    std::string args;
    for (int i = 1; i < argc; i++) {
        if (i > 1)
            args += " ";
        args += argv[i];
    }
    std::cout << args << std::endl;
    if (args == "--version")
        return 0;
    if (args ==
        "uninstall --name Slate Mock Fixture --exact --disable-interactivity --accept-source-agreements")
        return 0;
    if (args.starts_with(
            "install --id Microsoft.DotNet.DesktopRuntime.8 --exact --source winget --architecture x86 ")) {
        if (args.find("--force") != std::string::npos)
            return 0;
        return int(0x8a150061);
    }
    if (args.find("--silent --no-upgrade --accept-source-agreements --accept-package-agreements") ==
        std::string::npos)
        return 2;
    if (args.starts_with("install --id 9NKSQGP7F2NH --exact --source msstore "))
        return 0;
    if (args.starts_with("install --id Google.Chrome --exact --source winget "))
        return int(0x8a150061);
    if (args.starts_with("install --id Mozilla.Firefox --exact --source winget "))
        return 5;
    return 3;
}
