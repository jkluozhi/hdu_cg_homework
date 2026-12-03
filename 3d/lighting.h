#ifndef LIGHTING_H
#define LIGHTING_H
#include "math3d.h"

/* ============ Phong 光照：解耦为 4 个独立函数 ============ */

/* 环境光分量：I = ka*La（与方向无关） */
Vec3 ambientLight(Vec3 baseColor);

/* 兰伯特漫反射分量：I = kd*Ld*max(N·L, 0) */
Vec3 lambert(Vec3 baseColor, Vec3 N, Vec3 L);

/* 冯高光分量：I = ks*Ls*max(R·V, 0)^n */
Vec3 phongSpecular(Vec3 baseColor, Vec3 R, Vec3 V);

/* 阴影检测：从 posWorld 向点光源 Qw 发射线（Möller-Trumbore），
   判断是否被 mesh 的其它三角形遮挡。
   verts/faces/nf : 网格的世界系顶点、三角面索引、面数
   返回 1 = 在阴影中，0 = 可见 */
int shadowTest(Vec3 posWorld, Vec3 normalWorld,
               const Vec3* verts, const int* faces, int nf);

/* 顶层：按当前光照模式组合「环境光 + 兰伯特 + 冯高光 + 阴影」 */
Vec3 shadePhong(Vec3 baseColor, Vec3 posWorld, Vec3 normalWorld,
                const Vec3* verts, const int* faces, int nf);

/* 光照模式循环（按 s 键调用）：
   0 全部 -> 1 去阴影 -> 2 去高光 -> 3 去漫反射 -> 4 基础灰白 -> 回到 0 */
void cycleLightingMode(void);

#endif
