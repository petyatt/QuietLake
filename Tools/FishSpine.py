"""Shared five-segment hooked fish deformation, in local centimetres."""
BEND = """
float3 LQ = LP + fin;
float3 off = float3(0, side, 0) + fin;
float ya[5] = { 0, Y1, Y2, Y3, Y4 };
float pa[5] = { 0, P1, P2, P3, P4 };
float bent = abs(Y1) + abs(Y2) + abs(Y3) + abs(Y4) + abs(P1) + abs(P2) + abs(P3) + abs(P4);
if (bent > 0.0001)
{
    float segLen = Len / 5.0;
    float x = saturate(uSpine) * Len;
    float dx = x / 8.0;
    float3 S = 0;
    for (int i = 0; i < 8; i++)
    {
        float s = clamp(((i + 0.5) * dx) / segLen - 0.5, 0.0, 4.0);
        int i0 = min((int)floor(s), 3);
        float f = s - i0;
        float yy = lerp(ya[i0], ya[i0 + 1], f);
        float pp = lerp(pa[i0], pa[i0 + 1], f);
        S += dx * float3(cos(yy) * cos(pp), sin(yy) * cos(pp), sin(pp));
    }
    float s = clamp(x / segLen - 0.5, 0.0, 4.0);
    int i0 = min((int)floor(s), 3);
    float f = s - i0;
    float yaw = lerp(ya[i0], ya[i0 + 1], f);
    float pit = lerp(pa[i0], pa[i0 + 1], f);
    // The cross-section turns with the spine: pitch about Y, then yaw about Z.
    float cy = LQ.y + side, cz = LQ.z;
    float rx = -cz * sin(pit);
    float rz = cz * cos(pit);
    float3 r = float3(rx * cos(yaw) - cy * sin(yaw), rx * sin(yaw) + cy * cos(yaw), rz);
    off = S + r + float3(fin.x, 0, 0) - float3(x, LP.y, LP.z);
}
return off;
"""
