"""HLSL shared by M_VillageWater and its sun projection. Rebuild both after changes."""

SHELTER = """
    float2 dir = Flow.xy;
    float exposure = 1;
    if (ShoreUV.z > 0)
    {
        float2 uv = (pos - ShoreUV.xy) * ShoreUV.zw;
        float2 stepUV = dir * ShoreUV.zw;
        float open = 1;
        exposure = 0;
        const float reach[7] = {180, 430, 850, 1550, 2700, 4600, 7900};
        [unroll] for (int i=0; i<7; ++i)
        {
            open *= Texture2DSampleLevel(Shore, ShoreSampler, uv-stepUV*reach[i], 0).r;
            exposure += open / 7.0;
        }
    }
"""

GUST = """
        // Wind footprints are metres wide. Two velocities let patches assemble
        // and disperse instead of sweeping the same shape through every crest.
        float2 p = (pos - Flow.zw) * .001;
        float2 q = (pos - .63*Flow.zw) * .001;
        float a = sin(dot(p,float2(1.63,.72)) + 1.24*sin(dot(q,float2(-.85,1.13))));
        float b = sin(dot(q,float2(-1.35,2.47)) + 1.36*sin(dot(p,float2(2.27,1.79))));
        float patch = smoothstep(-.63,.74,.53*a+.47*b);
        float fresh = smoothstep(.32,.9,Amount);
        float shelter = lerp(.14,1.0,exposure);
"""

PACKET = """
        // A short wind crest has a finite span and lifetime. Each cell launches
        // successive packets with independent bearings, lengths and phases.
        // Local coordinates keep phase continuous across neighbouring pixels.
        const float spacing = 96;
        float2 grid = pos / spacing;
        float2 base = floor(grid);
        [unroll] for (int row=-1; row<=1; ++row)
        [unroll] for (int col=-1; col<=1; ++col)
        {
            float2 cell = base + float2(col,row);
            uint seed = asuint(int(cell.x)) * 1597334677u ^ asuint(int(cell.y)) * 3812015801u ^ 0x6d2b79f5u;
            seed ^= seed >> 16; seed *= 2246822519u; seed ^= seed >> 13;
            float rate = .54 + .24*((seed & 255u)/255.0);
            float cycle = Seconds*rate + ((seed >> 8) & 65535u)/65536.0;
            uint event = seed + uint(floor(cycle))*747796405u;
            event ^= event >> 16; event *= 2246822519u; event ^= event >> 13;
            float4 rnd = float4(event & 255u, (event >> 8) & 255u, (event >> 16) & 255u, event >> 24)/255.0;
            float age = frac(cycle);
            float t = (age-.5)/rate;
            float2 centre = cell + .5 + (rnd.xy-.5)*.28;
            float2 axis = normalize(dir + float2(-dir.y,dir.x) * (rnd.z-.5)*.92);
            float k = 6.2831853 / lerp(28,55,rnd.w);
            // Group velocity is half the phase velocity for deep water (cm/s).
            float travel = .5*sqrt(980/k)*t;
            float2 delta = (grid-centre)*spacing;
            float u = dot(delta,axis) - travel;
            float v = dot(delta,float2(-axis.y,axis.x));
            // At most .14 cells of jitter, .45 of travel and .86 of radius.
            // Both slope and derivative vanish before a cell leaves the 3x3 set.
            float r2 = (u*u/(.73*.73) + v*v/(.86*.86))/(spacing*spacing);
            float envelope = 1-smoothstep(.04,1,r2);
            envelope *= smoothstep(0,.24,age)*(1-smoothstep(.66,1,age));
            float bend = .34*(rnd.x-.5)*v/spacing;
            float phase = k*(u-travel+bend*v) + 6.2831853*frac(rnd.y*17.31);
"""
