#pragma once
#include <cmath>
#include <string>
#include <vector>
#include <cctype>
#include <algorithm>

struct Point3D {
    double x, y, z;
    long long val;
    int gap;
    bool prime;
    bool fib;
    bool alpha137;
    bool atomMagic;
};

struct FormulaParser {
    std::string src;
    size_t pos = 0;
    double p_val = 1.0;
    bool ok = true;

    void skip() { while (pos < src.size() && std::isspace((unsigned char)src.at(pos))) pos++; }

    double parseExpr() {
        double v = parseTerm();
        while (ok) {
            skip();
            if (pos < src.size() && src.at(pos) == '+') { pos++; v += parseTerm(); }
            else if (pos < src.size() && src.at(pos) == '-') { pos++; v -= parseTerm(); }
            else break;
        }
        return v;
    }

    double parseTerm() {
        double v = parseFactor();
        while (ok) {
            skip();
            if (pos < src.size() && src.at(pos) == '*') { pos++; v *= parseFactor(); }
            else if (pos < src.size() && (src.at(pos) == '/' || src.at(pos) == ':')) {
                pos++;
                double d = parseFactor();
                if (std::abs(d) < 1e-15) { ok = false; return 0.0; }
                v /= d;
            } else break;
        }
        return v;
    }

    double parseFactor() {
        skip();
        if (pos >= src.size()) { ok = false; return 0.0; }
        if (src.at(pos) == '+') { pos++; return parseFactor(); }
        if (src.at(pos) == '-') { pos++; return -parseFactor(); }
        if (src.at(pos) == '(') {
            pos++;
            double v = parseExpr();
            skip();
            if (pos < src.size() && src.at(pos) == ')') pos++;
            else ok = false;
            return v;
        }
        if (std::isalpha((unsigned char)src.at(pos))) {
            size_t start = pos;
            while (pos < src.size() && std::isalpha((unsigned char)src.at(pos))) pos++;
            std::string id = src.substr(start, pos - start);
            std::transform(id.begin(), id.end(), id.begin(), ::tolower);
            if (id == "p") return p_val;
            if (id == "pi") return 3.14159265358979323846;
            if (id == "phi") return 1.61803398874989484820;
            if (id == "e") return 2.71828182845904523536;
            if (id == "alpha") return 137.035999084;
            skip();
            if (pos < src.size() && src.at(pos) == '(') {
                pos++;
                double arg = parseExpr();
                skip();
                if (pos < src.size() && src.at(pos) == ')') pos++;
                else ok = false;
                if (id == "sqrt" || id == "pierwiastek") {
                    if (arg < 0.0) { ok = false; return 0.0; }
                    return std::sqrt(arg);
                }
                if (id == "sin") return std::sin(arg);
                if (id == "cos") return std::cos(arg);
                if (id == "log") return arg > 0.0 ? std::log(arg) : (ok = false, 0.0);
            }
            ok = false;
            return 0.0;
        }
        size_t start = pos;
        while (pos < src.size() && (std::isdigit((unsigned char)src.at(pos)) || src.at(pos) == '.' || src.at(pos) == ',')) {
            if (src.at(pos) == ',') src.at(pos) = '.';
            pos++;
        }
        if (start == pos) { ok = false; return 0.0; }
        return std::stod(src.substr(start, pos - start));
    }

    static bool eval(const std::string& raw, double p, double& out) {
        std::string trimmed;
        for (char c : raw) if (!std::isspace((unsigned char)c)) trimmed.push_back(c);
        if (trimmed.empty()) return false;
        char first = trimmed.at(0);
        std::string full = (first == '*' || first == '/' || first == ':' || first == '+' || first == '-')
                           ? ("p " + raw) : ("p * " + raw);
        FormulaParser fp{full, 0, p, true};
        out = fp.parseExpr();
        fp.skip();
        return fp.ok && fp.pos == fp.src.size() && std::isfinite(out);
    }
};

inline int nthPrimeUpperBound(int targetPrimes) {
    if (targetPrimes < 6) return 15;
    double dn = (double)targetPrimes;
    return (int)(dn * (std::log(dn) + std::log(std::log(dn)))) + 100;
}

inline void mapToShape(double& x, double& y, double& z, int shapeMode) {
    if (shapeMode == 1) { // Szescian (Kostka 3D)
        double m = std::max({std::abs(x), std::abs(y), std::abs(z)});
        if (m > 1e-9) { x = (x / m) * 0.78; y = (y / m) * 0.78; z = (z / m) * 0.78; }
    } else if (shapeMode == 2) { // Piramida / Trojkat 3D (Czworoscian foremny)
        const double invS3 = 0.5773502691896257;
        double n0 = ( x + y + z) * invS3;
        double n1 = ( x - y - z) * invS3;
        double n2 = (-x + y - z) * invS3;
        double n3 = (-x - y + z) * invS3;
        double m = std::max({n0, n1, n2, n3});
        if (m > 1e-9) { double s = 0.52 / m; x *= s; y *= s; z *= s; }
    } else if (shapeMode == 3) { // Torus (Pierscien 3D)
        double rHoriz = std::sqrt(x * x + z * z);
        double ang = std::atan2(z, x);
        double R = 0.72, r = 0.34;
        double newR = R + r * rHoriz * (y >= 0.0 ? 1.0 : -1.0);
        // Plynne zawiniecie sfery w torus
        double lat = std::asin(std::max(-1.0, std::min(1.0, y)));
        double tube = R + r * std::cos(lat * 2.0);
        x = tube * std::cos(ang);
        z = tube * std::sin(ang);
        y = r * std::sin(lat * 2.0);
    }
}

inline std::vector<Point3D> buildSphere(int targetPrimes, const std::string& expr, bool& validExpr, std::string& labelOut, int shapeMode = 0) {
    targetPrimes = std::max(5, std::min(250000, targetPrimes));
    std::string clean = expr;
    while (!clean.empty() && std::isspace((unsigned char)clean.front())) clean.erase(clean.begin());
    while (!clean.empty() && std::isspace((unsigned char)clean.back())) clean.pop_back();

    bool useCustom = !clean.empty();
    validExpr = true;
    if (useCustom) {
        double test = 0.0;
        if (!FormulaParser::eval(clean, 7.0, test)) {
            validExpr = false;
            labelOut = "Błąd wzoru! (np. * 3.141, : 3.14, * pierwiastek(3))";
            useCustom = false;
        } else {
            labelOut = "Aktywny: f(p) = p " + clean;
        }
    } else {
        labelOut = "Sfera Fibonacciego (137.5°)";
    }

    int limit = nthPrimeUpperBound(targetPrimes);
    std::vector<uint8_t> isPrime(limit + 1, 1);
    isPrime.at(0) = 0;
    isPrime.at(1) = 0;
    for (int i = 2; i * i <= limit; ++i) {
        if (isPrime.at(i)) {
            for (int j = i * i; j <= limit; j += i) isPrime.at(j) = 0;
        }
    }

    int maxNum = 2;
    int found = 0;
    for (int i = 2; i <= limit; ++i) {
        if (isPrime.at(i)) {
            found++;
            if (found == targetPrimes) { maxNum = i; break; }
        }
    }

    std::vector<uint8_t> isFib(maxNum + 1, 0);
    long long a = 1, b = 2;
    while (a <= maxNum) {
        isFib.at((size_t)a) = 1;
        long long t = a + b;
        a = b; b = t;
    }

    std::vector<uint8_t> isAtom(maxNum + 1, 0);
    int nuclearMagic[] = {2, 8, 20, 28, 50, 82, 126, 184};
    for (int m : nuclearMagic) if (m <= maxNum) isAtom.at(m) = 1;
    for (int shell = 1; 2 * shell * shell <= maxNum; ++shell) {
        isAtom.at(2 * shell * shell) = 1;
    }

    const double golden = 3.14159265358979323846 * (3.0 - std::sqrt(5.0));
    std::vector<Point3D> pts(maxNum);

    #pragma omp parallel for schedule(static)
    for (int idx = 1; idx <= maxNum; ++idx) {
        double y = 1.0 - (2.0 * (idx - 0.5)) / maxNum;
        double r = std::sqrt(std::max(0.0, 1.0 - y * y));
        double theta = idx * golden;
        if (useCustom) {
            double val = 0.0;
            if (FormulaParser::eval(clean, (double)idx, val)) theta = val;
        }
        bool isAlpha = (idx % 137 == 0);
        double px = std::cos(theta) * r, py = y, pz = std::sin(theta) * r;
        mapToShape(px, py, pz, shapeMode);
        pts.at(idx - 1) = {px, py, pz, (long long)idx, 0, isPrime.at(idx) != 0, isFib.at(idx) != 0, isAlpha, isAtom.at(idx) != 0};
    }
    long long prevPrime = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
        if (pts[i].prime) {
            pts[i].gap = (prevPrime == 0) ? 1 : (int)(pts[i].val - prevPrime);
            prevPrime = pts[i].val;
        }
    }
    return pts;
}
