// d3dx9_41: the matrix and vector functions (row-major, row vectors, like D3DX).
#include <cmath>
#include <cstring>

#include "../shim.h"

using namespace shim;


namespace {
struct Mat { float m[4][4]; };
struct Vec { float x, y, z; };

float f(const Args& a, int i) { const uint32_t v = a[i]; float r; std::memcpy(&r, &v, 4); return r; }
Mat load(uint32_t p) { Mat r; std::memcpy(&r, rt::host_ptr(p), sizeof r); return r; }
uint32_t store(uint32_t p, const Mat& v) { std::memcpy(rt::host_ptr(p), &v, sizeof v); return p; }
Vec loadv(uint32_t p) { Vec r; std::memcpy(&r, rt::host_ptr(p), sizeof r); return r; }
Mat identity() { Mat r{}; for (int i = 0; i < 4; ++i) r.m[i][i] = 1; return r; }
Mat mul(const Mat& a, const Mat& b) {
    Mat r{};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) r.m[i][j] += a.m[i][k] * b.m[k][j];
    return r;
}
Vec sub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec unit(Vec a) { const float l = std::sqrt(dot(a, a)); return l > 0 ? Vec{a.x / l, a.y / l, a.z / l} : a; }
Mat rotation(int i, int j, float angle) {
    Mat r = identity();
    r.m[i][i] = r.m[j][j] = std::cos(angle);
    r.m[i][j] = std::sin(angle);
    r.m[j][i] = -std::sin(angle);
    return r;
}
}  // namespace

STDCALL(d3dx9_41, D3DXMatrixMultiply, 3) {
    return store(a[0], mul(load(a[1]), load(a[2])));
}
STDCALL(d3dx9_41, D3DXMatrixTranspose, 2) {
    const Mat s = load(a[1]);
    Mat r;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) r.m[i][j] = s.m[j][i];
    return store(a[0], r);
}
STDCALL(d3dx9_41, D3DXMatrixTranslation, 4) {
    Mat r = identity();
    r.m[3][0] = f(a, 1); r.m[3][1] = f(a, 2); r.m[3][2] = f(a, 3);
    return store(a[0], r);
}
STDCALL(d3dx9_41, D3DXMatrixScaling, 4) {
    Mat r = identity();
    r.m[0][0] = f(a, 1); r.m[1][1] = f(a, 2); r.m[2][2] = f(a, 3);
    return store(a[0], r);
}
STDCALL(d3dx9_41, D3DXMatrixRotationX, 2) { return store(a[0], rotation(1, 2, f(a, 1))); }
STDCALL(d3dx9_41, D3DXMatrixRotationY, 2) { return store(a[0], rotation(2, 0, f(a, 1))); }
STDCALL(d3dx9_41, D3DXMatrixRotationZ, 2) { return store(a[0], rotation(0, 1, f(a, 1))); }
STDCALL(d3dx9_41, D3DXMatrixRotationAxis, 3) {
    const Vec v = unit(loadv(a[1]));
    const float s = std::sin(f(a, 2)), k = std::cos(f(a, 2)), t = 1 - k;
    Mat r = identity();
    r.m[0][0] = t * v.x * v.x + k;       r.m[0][1] = t * v.x * v.y + s * v.z; r.m[0][2] = t * v.x * v.z - s * v.y;
    r.m[1][0] = t * v.x * v.y - s * v.z; r.m[1][1] = t * v.y * v.y + k;       r.m[1][2] = t * v.y * v.z + s * v.x;
    r.m[2][0] = t * v.x * v.z + s * v.y; r.m[2][1] = t * v.y * v.z - s * v.x; r.m[2][2] = t * v.z * v.z + k;
    return store(a[0], r);
}
STDCALL(d3dx9_41, D3DXMatrixLookAtRH, 4) {
    const Vec eye = loadv(a[1]), z = unit(sub(eye, loadv(a[2]))), x = unit(cross(loadv(a[3]), z)), y = cross(z, x);
    const Mat r = {{{x.x, y.x, z.x, 0}, {x.y, y.y, z.y, 0}, {x.z, y.z, z.z, 0}, {-dot(x, eye), -dot(y, eye), -dot(z, eye), 1}}};
    return store(a[0], r);
}
STDCALL(d3dx9_41, D3DXMatrixPerspectiveFovRH, 5) {
    const float ys = 1.0f / std::tan(f(a, 1) / 2), xs = ys / f(a, 2), zn = f(a, 3), zf = f(a, 4);
    const Mat r = {{{xs, 0, 0, 0}, {0, ys, 0, 0}, {0, 0, zf / (zn - zf), -1}, {0, 0, zn * zf / (zn - zf), 0}}};
    return store(a[0], r);
}
STDCALL(d3dx9_41, D3DXMatrixOrthoLH, 5) {
    const float w = f(a, 1), h = f(a, 2), zn = f(a, 3), zf = f(a, 4);
    const Mat r = {{{2 / w, 0, 0, 0}, {0, 2 / h, 0, 0}, {0, 0, 1 / (zf - zn), 0}, {0, 0, zn / (zn - zf), 1}}};
    return store(a[0], r);
}
STDCALL(d3dx9_41, D3DXMatrixInverse, 3) {  // (out, float* determinant, in); NULL if singular
    const Mat s = load(a[2]);
    double w[4][8] = {};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) w[i][j] = s.m[i][j];
        w[i][4 + i] = 1;
    }
    double det = 1;
    for (int c = 0; c < 4; ++c) {
        int p = c;
        for (int i = c + 1; i < 4; ++i)
            if (std::fabs(w[i][c]) > std::fabs(w[p][c])) p = i;
        if (w[p][c] == 0) return 0;
        if (p != c) {
            for (int j = 0; j < 8; ++j) std::swap(w[p][j], w[c][j]);
            det = -det;
        }
        det *= w[c][c];
        const double inv = 1 / w[c][c];
        for (int j = 0; j < 8; ++j) w[c][j] *= inv;
        for (int i = 0; i < 4; ++i)
            if (i != c) {
                const double k = w[i][c];
                for (int j = 0; j < 8; ++j) w[i][j] -= k * w[c][j];
            }
    }
    if (a[1]) { const float d = float(det); std::memcpy(rt::host_ptr(a[1]), &d, 4); }
    Mat r;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) r.m[i][j] = float(w[i][4 + j]);
    return store(a[0], r);
}
static uint32_t transform(const Args& a, float w, bool project) {
    const Vec v = loadv(a[1]);
    const Mat m = load(a[2]);
    float r[4];
    for (int j = 0; j < 4; ++j) r[j] = v.x * m.m[0][j] + v.y * m.m[1][j] + v.z * m.m[2][j] + w * m.m[3][j];
    if (project)
        for (int j = 0; j < 3; ++j) r[j] /= r[3];
    std::memcpy(rt::host_ptr(a[0]), r, 12);
    return a[0];
}
STDCALL(d3dx9_41, D3DXVec3TransformCoord, 3) { return transform(a, 1, true); }
STDCALL(d3dx9_41, D3DXVec3TransformNormal, 3) { return transform(a, 0, false); }
