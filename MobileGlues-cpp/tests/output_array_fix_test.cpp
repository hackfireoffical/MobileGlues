// Build: g++ -std=c++17 -I../gl/glsl output_array_fix_test.cpp ../gl/glsl/output_array_fix.cpp -o oafix_test && ./oafix_test
#include "output_array_fix.h"
#include <iostream>

static int fails = 0;
static void check(bool ok, const char* what) {
    std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
    if (!ok) ++fails;
}

int main() {
    std::string dyn =
        "#version 300 es\nprecision highp float;\n"
        "layout(location = 0) out highp vec4 fragColor[2];\nuniform int u;\n"
        "void main()\n{\n    int i = u;\n    fragColor[i] = vec4(1.0);\n    fragColor[0] = vec4(0.0);\n"
        "    if (u > 3) { return; }\n}\n";
    std::string r = fixDynamicOutputArrays(dyn);
    check(r.find("out highp vec4 fragColor[") == std::string::npos, "output array declaration removed");
    check(r.find("layout(location = 1) out highp vec4 fragColor_mg1;") != std::string::npos, "per-element outputs with locations");
    check(r.find("fragColor_mgarr[i] = ") != std::string::npos, "dynamic index kept on shadow array");
    check(r.find("{ fragColor_mg0 = fragColor_mgarr[0];") != std::string::npos, "copy-out before early return");

    std::string constOnly =
        "layout(location = 0) out highp vec4 c[2];\nvoid main(){ c[0]=vec4(1.0); c[1]=vec4(0.0); }\n";
    check(fixDynamicOutputArrays(constOnly) == constOnly, "constant-only arrays unchanged");

    return fails;
}
