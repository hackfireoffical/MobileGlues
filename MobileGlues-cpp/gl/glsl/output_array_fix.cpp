// MobileGlues - gl/glsl/output_array_fix.cpp
// Licensed under the GNU Lesser General Public License v2.1
// SPDX-License-Identifier: LGPL-2.1-only
#include "output_array_fix.h"
#include <cctype>
#include <regex>
#include <string>
#include <vector>

namespace {

struct OutArray {
    size_t declBegin, declEnd;
    int location;      // -1 if none
    std::string prec;  // "highp " etc, may be empty
    std::string type;
    std::string name;
    int count;
};

bool isIdentChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// True if `name[` appears anywhere outside the declaration with a non-literal index.
bool hasDynamicIndex(const std::string& s, const OutArray& a) {
    size_t pos = 0;
    while ((pos = s.find(a.name, pos)) != std::string::npos) {
        size_t end = pos + a.name.size();
        bool startOk = pos == 0 || !isIdentChar(s[pos - 1]);
        bool endOk = end >= s.size() || !isIdentChar(s[end]);
        if (startOk && endOk && !(pos >= a.declBegin && pos < a.declEnd)) {
            size_t i = end;
            while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
            if (i < s.size() && s[i] == '[') {
                size_t j = i + 1;
                while (j < s.size() && std::isspace(static_cast<unsigned char>(s[j]))) ++j;
                size_t k = j;
                while (k < s.size() && std::isdigit(static_cast<unsigned char>(s[k]))) ++k;
                size_t m = k;
                while (m < s.size() && std::isspace(static_cast<unsigned char>(s[m]))) ++m;
                bool literal = k > j && m < s.size() && s[m] == ']';
                if (!literal) return true;
            }
        }
        pos = end;
    }
    return false;
}

// Replace every whole-word `name` with `repl`.
void renameUses(std::string& s, const std::string& name, const std::string& repl) {
    std::string out;
    out.reserve(s.size() + 64);
    size_t pos = 0;
    while (pos < s.size()) {
        size_t f = s.find(name, pos);
        if (f == std::string::npos) { out.append(s, pos, std::string::npos); break; }
        size_t end = f + name.size();
        bool startOk = f == 0 || !isIdentChar(s[f - 1]);
        bool endOk = end >= s.size() || !isIdentChar(s[end]);
        out.append(s, pos, f - pos);
        out += (startOk && endOk) ? repl : name;
        pos = end;
    }
    s.swap(out);
}

size_t findMainBodyEnd(const std::string& s, size_t& bodyBegin) {
    static const std::regex mainRe(R"(void\s+main\s*\(\s*(?:void)?\s*\)\s*\{)");
    std::smatch m;
    if (!std::regex_search(s, m, mainRe)) return std::string::npos;
    bodyBegin = static_cast<size_t>(m.position(0) + m.length(0));
    int depth = 1;
    for (size_t i = bodyBegin; i < s.size(); ++i) {
        if (s[i] == '{') ++depth;
        else if (s[i] == '}' && --depth == 0) return i;
    }
    return std::string::npos;
}

} // namespace

std::string fixDynamicOutputArrays(const std::string& essl) {
    static const std::regex declRe(
        R"((?:layout\s*\(\s*location\s*=\s*(\d+)\s*\)\s*)?out\s+((?:highp|mediump|lowp)\s+)?(\w+)\s+(\w+)\s*\[\s*(\d+)\s*\]\s*;)");

    std::vector<OutArray> arrays;
    for (auto it = std::sregex_iterator(essl.begin(), essl.end(), declRe); it != std::sregex_iterator(); ++it) {
        const std::smatch& m = *it;
        OutArray a;
        a.declBegin = static_cast<size_t>(m.position(0));
        a.declEnd = a.declBegin + static_cast<size_t>(m.length(0));
        a.location = m[1].matched ? std::stoi(m[1].str()) : -1;
        a.prec = m[2].matched ? m[2].str() : "";
        a.type = m[3].str();
        a.name = m[4].str();
        a.count = std::stoi(m[5].str());
        if (a.count > 0 && a.count <= 16 && hasDynamicIndex(essl, a)) arrays.push_back(a);
    }
    if (arrays.empty()) return essl;

    std::string result = essl;
    // Work back to front so earlier offsets stay valid.
    for (auto it = arrays.rbegin(); it != arrays.rend(); ++it) {
        const OutArray& a = *it;
        std::string shadow = a.name + "_mgarr";
        std::string decl;
        decl += a.prec + a.type + " " + shadow + "[" + std::to_string(a.count) + "];\n";
        for (int i = 0; i < a.count; ++i) {
            if (a.location >= 0) decl += "layout(location = " + std::to_string(a.location + i) + ") ";
            decl += "out " + a.prec + a.type + " " + a.name + "_mg" + std::to_string(i) + ";\n";
        }
        result.replace(a.declBegin, a.declEnd - a.declBegin, decl);
    }

    // Redirect every remaining use of the array to the shadow copy.
    for (const OutArray& a : arrays) {
        // The declarations we just wrote do not contain `name` as a whole word
        // (they use name_mgN / name_mgarr), so a plain rename is safe.
        renameUses(result, a.name, a.name + "_mgarr");
    }

    // Copy the shadows out at the end of main() and before any early return.
    size_t bodyBegin = 0;
    size_t bodyEnd = findMainBodyEnd(result, bodyBegin);
    if (bodyEnd == std::string::npos) return essl; // cannot do it safely, leave untouched

    std::string copy;
    for (const OutArray& a : arrays)
        for (int i = 0; i < a.count; ++i)
            copy += a.name + "_mg" + std::to_string(i) + " = " + a.name + "_mgarr[" + std::to_string(i) + "]; ";

    std::string body = result.substr(bodyBegin, bodyEnd - bodyBegin);
    static const std::regex retRe(R"(\breturn\s*;)");
    body = std::regex_replace(body, retRe, "{ " + copy + "return; }");
    result = result.substr(0, bodyBegin) + body + "    " + copy + "\n" + result.substr(bodyEnd);
    return result;
}
