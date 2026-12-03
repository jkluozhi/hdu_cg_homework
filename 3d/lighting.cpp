#include "lighting.h"
#include "camera.h"   /* 用 gEye 计算视线方向 V */
#include <math.h>
#include <stdio.h>

/* =====================================================================
 *  Phong 光照参数 —— 想改效果，直接改下面这些常量即可
 * ===================================================================== */
static Vec3   Qw = { 3.0, 3.0, 4.0 };  /* 点光源世界坐标 */
static Vec3   La = { 1.0, 1.0, 1.0 };  /* 环境光颜色 */
static Vec3   Ld = { 1.0, 1.0, 1.0 };  /* 漫反射光源颜色 */
static Vec3   Ls = { 1.0, 1.0, 1.0 };  /* 高光颜色 */
static double ka = 0.20;               /* 环境光系数 */
static double kd = 0.70;               /* 漫反射系数 */
static double ks = 0.50;               /* 高光系数 */
static double n  = 32.0;               /* 高光指数（越大高光越集中） */

/* 光照模式：0 全部 / 1 去阴影 / 2 去高光 / 3 去漫反射 / 4 基础灰白 */
static int gLightingMode = 0;
static const char* gModeName[] = {
    "全部光照(环境+漫反射+高光+阴影)",
    "环境+漫反射+高光(无阴影)",
    "环境+漫反射(无高光)",
    "环境光(无漫反射)",
    "基础灰白(无光照)"
};

void cycleLightingMode(void)
{
    gLightingMode = (gLightingMode + 1) % 5;
    printf("[光照模式 %d] %s\n", gLightingMode, gModeName[gLightingMode]);
}

/* ---- 环境光：与方向无关 ---- */
Vec3 ambientLight(Vec3 baseColor)
{
    Vec3 c;
    c.x = baseColor.x * ka * La.x;
    c.y = baseColor.y * ka * La.y;
    c.z = baseColor.z * ka * La.z;
    return c;
}

/* ---- 兰伯特漫反射：max(N·L, 0) ---- */
Vec3 lambert(Vec3 baseColor, Vec3 N, Vec3 L)
{
    double ndotl = vdot(N, L);
    if (ndotl < 0.0) ndotl = 0.0;
    Vec3 c;
    c.x = baseColor.x * kd * Ld.x * ndotl;
    c.y = baseColor.y * kd * Ld.y * ndotl;
    c.z = baseColor.z * kd * Ld.z * ndotl;
    return c;
}

/* ---- 冯高光：max(R·V, 0)^n ---- */
Vec3 phongSpecular(Vec3 baseColor, Vec3 R, Vec3 V)
{
    double rdotv = vdot(R, V);
    if (rdotv < 0.0) rdotv = 0.0;
    double spec = pow(rdotv, n);
    Vec3 c;
    c.x = baseColor.x * ks * Ls.x * spec;
    c.y = baseColor.y * ks * Ls.y * spec;
    c.z = baseColor.z * ks * Ls.z * spec;
    return c;
}

/* ---- 阴影检测：Möller-Trumbore 线段-三角形求交 ----
   伪代码思路：
     1. 把起点沿面法向量外移一点点（避免与自身三角形自相交）
     2. 射线方向 D = normalize(Qw - origin)，有效范围 t ∈ (0, |Qw-origin|)
     3. 对每个三角形：
          e1 = v1-v0, e2 = v2-v0
          p  = D × e2, det = e1·p        （det≈0 说明平行，跳过）
          u  = (origin-v0)·p / det       （重心坐标 u）
          q  = (origin-v0) × e1
          v  = D·q / det                 （重心坐标 v）
          若 u∈[0,1] 且 v∈[0,1] 且 u+v≤1，则命中，t = e2·q / det
          若 t ∈ (0, tmax) → 被遮挡，返回在阴影中
     4. 都没命中 → 可见 */
int shadowTest(Vec3 posWorld, Vec3 normalWorld,
               const Vec3* verts, const int* faces, int nf)
{
    Vec3 N = vnorm(normalWorld);
    Vec3 origin = { posWorld.x + N.x * 1e-4,
                    posWorld.y + N.y * 1e-4,
                    posWorld.z + N.z * 1e-4 };

    Vec3 dir = vsub(Qw, origin);
    double tmax = sqrt(vdot(dir, dir));
    if (tmax < 1e-9) return 0;
    Vec3 D = { dir.x / tmax, dir.y / tmax, dir.z / tmax };

    for (int f = 0; f < nf; f++) {
        const Vec3& v0 = verts[faces[3 * f + 0]];
        const Vec3& v1 = verts[faces[3 * f + 1]];
        const Vec3& v2 = verts[faces[3 * f + 2]];

        Vec3 e1 = vsub(v1, v0);
        Vec3 e2 = vsub(v2, v0);
        Vec3 p  = vcross(D, e2);
        double det = vdot(e1, p);
        if (fabs(det) < 1e-9) continue;          /* 平行 */

        double inv = 1.0 / det;
        Vec3 tv = vsub(origin, v0);
        double u = vdot(tv, p) * inv;
        if (u < 0.0 || u > 1.0) continue;

        Vec3 q = vcross(tv, e1);
        double v = vdot(D, q) * inv;
        if (v < 0.0 || u + v > 1.0) continue;

        double t = vdot(e2, q) * inv;
        if (t > 1e-6 && t < tmax) return 1;      /* 命中，被遮挡 */
    }
    return 0;
}

/* ---- 顶层：按光照模式组合各分量 ---- */
Vec3 shadePhong(Vec3 baseColor, Vec3 posWorld, Vec3 normalWorld,
                const Vec3* verts, const int* faces, int nf)
{
    if (gLightingMode >= 4) return baseColor;   /* 模式4：基础灰白，无光照 */

    Vec3 N = vnorm(normalWorld);
    Vec3 L = vnorm(vsub(Qw, posWorld));    /* 面 -> 光源 */
    Vec3 V = vnorm(vsub(gEye, posWorld));  /* 面 -> 眼睛 */

    Vec3 c = ambientLight(baseColor);      /* 环境光：模式 0~3 都保留 */

    double ndotl = vdot(N, L);
    if (ndotl > 0.0) {
        /* 阴影检测：仅模式 0 需要 */
        if (gLightingMode == 0 && shadowTest(posWorld, normalWorld, verts, faces, nf))
            return c;                      /* 阴影中只剩环境光 */

        /* 兰伯特漫反射：模式 0~2 */
        if (gLightingMode <= 2) {
            Vec3 dif = lambert(baseColor, N, L);
            c.x += dif.x; c.y += dif.y; c.z += dif.z;
        }

        /* 冯高光：模式 0~1 */
        if (gLightingMode <= 1) {
            Vec3 R;                        /* 理想反射方向 R = 2(N·L)N - L */
            R.x = 2.0 * ndotl * N.x - L.x;
            R.y = 2.0 * ndotl * N.y - L.y;
            R.z = 2.0 * ndotl * N.z - L.z;
            Vec3 spe = phongSpecular(baseColor, R, V);
            c.x += spe.x; c.y += spe.y; c.z += spe.z;
        }
    }

    if (c.x > 1.0) c.x = 1.0;  if (c.x < 0.0) c.x = 0.0;
    if (c.y > 1.0) c.y = 1.0;  if (c.y < 0.0) c.y = 0.0;
    if (c.z > 1.0) c.z = 1.0;  if (c.z < 0.0) c.z = 0.0;
    return c;
}
