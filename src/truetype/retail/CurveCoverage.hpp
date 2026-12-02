#pragma once

namespace retail
{
    // Area swept by an oriented outline inside the current output pixel.
    inline constexpr char CurveCoverage[] = R"(
uint word(Texture2D data, uint width, uint index) {
    uint4 b = (uint4)round(data.Load(int3(index % width,index / width,0))*255);
    return b.r | (b.g<<8) | (b.b<<16) | (b.a<<24);
}
float2 pointAt(Texture2D data, uint width, uint index) {
    uint v=word(data,width,index);
    return float2(v&65535,v>>16)/128.0-1;
}
float cross2(float2 a,float2 b) { return a.x*b.y-a.y*b.x; }
float2 devicePoint(float2 p,float2 dx,float2 dy,float inv) {
    return float2(cross2(p,dy),cross2(dx,p))*inv;
}
float2 bezier(float2 a,float2 b,float2 c,float t) {
    return lerp(lerp(a,b,t),lerp(b,c,t),t);
}
// Parameter of a coordinate on a monotone Bezier span, clamped to its endpoints.
float crossing(float a,float b,float c,float value) {
    if (a==c) return 0;
    float u=saturate((value-a)/(c-a));
    if (u==0 || u==1) return u;
    float m=saturate((b-a)/(c-a));
    return u/(m+sqrt(lerp(m*m,(1-m)*(1-m),u)));
}
float spanCoverage(float2 a,float2 b,float2 c,bool filtered) {
    if(a.y==c.y) return 0;
    if(!filtered) {
        // A shared vertex belongs only to the span that starts at its lower y.
        if (min(a.y,c.y)>0 || max(a.y,c.y)<=0) return 0;
        float t=crossing(a.y,b.y,c.y,0);
        return bezier(a,b,c,t).x>0 ? sign(c.y-a.y) : 0;
    }
    float y0=clamp(a.y,-.5,.5), y1=clamp(c.y,-.5,.5);
    if (y0==y1 || max(a.x,c.x)<=-.5) return 0;
    if (min(a.x,c.x)>=.5) return y1-y0;
    if (a.x==c.x) return saturate(a.x+.5)*(y1-y0);
    float start=crossing(a.y,b.y,c.y,y0), end=crossing(a.y,b.y,c.y,y1);
    float left=clamp(crossing(a.x,b.x,c.x,-.5),start,end);
    float right=clamp(crossing(a.x,b.x,c.x,.5),start,end);
    float t0=min(left,right), t1=max(left,right);
    float2 p=bezier(a,b,c,t0), r=bezier(a,b,c,t1);
    // The part to the right of the pixel contributes its full signed height.
    float area=(c.x>a.x) ? y1-r.y : p.y-y0;
    // Integral of (x+.5) dy over the interior. Simpson's rule is exact for
    // this cubic integrand. q is the middle control of the clipped quadratic.
    float2 q=lerp(lerp(a,b,t0),lerp(b,c,t0),t1);
    float mid=.25*(p.x+2*q.x+r.x)+.5;
    return area+((p.x+.5)*(q.y-p.y)+2*mid*(r.y-p.y)+(r.x+.5)*(r.y-q.y))/3;
}
float extremum(float a,float b,float c) {
    float ab=b-a, bc=c-b;
    return ((ab>0 && bc<0) || (ab<0 && bc>0)) ? ab/(ab-bc) : 1;
}
float curveCoverage(float2 a,float2 b,float2 c,bool filtered) {
    float halfWidth=filtered ? .5 : 0;
    float2 low=min(a,min(b,c)), high=max(a,max(b,c));
    if(high.x<=-halfWidth || high.y< -halfWidth || low.y>halfWidth) return 0;
    if(low.x>halfWidth)
        return filtered ? clamp(c.y,-.5,.5)-clamp(a.y,-.5,.5)
                        : float(c.y>0)-float(a.y>0);
    float tx=filtered ? extremum(a.x,b.x,c.x) : 1;
    float ty=extremum(a.y,b.y,c.y);
    float first=min(tx,ty), second=max(tx,ty);
    if(first>=1) return spanCoverage(a,b,c,filtered);
    float2 p=lerp(a,b,first), q=lerp(b,c,first), split=lerp(p,q,first);
    float area=spanCoverage(a,p,split,filtered);
    if(second>first && second<1) {
        float t=(second-first)/(1-first);
        float2 u=lerp(split,q,t), v=lerp(q,c,t), middle=lerp(u,v,t);
        area+=spanCoverage(split,u,middle,filtered);
        return area+spanCoverage(middle,v,c,filtered);
    }
    return area+spanCoverage(split,q,c,filtered);
}
float4 sampleMaterial(Texture2D data, SamplerState samplerState,float2 uv) {
    uint width,height;
    data.GetDimensions(width,height);
    uint header=word(data,width,0), sourceHeight=header&65535;
    float tileExtent=float(header>>16);
    float2 size=float2(width,sourceHeight),p=uv*size;
    bool expanded=all(uv>=2);
    float2 anchor=floor(uv)-2;
    float2 scale=expanded ? tileExtent.xx : size;
    float2 dx=ddx(uv)*scale,dy=ddy(uv)*scale;
    if(expanded) {
        p=anchor+frac(uv)*tileExtent-4;
    }
    uint2 cell=(uint2)clamp(expanded ? anchor : floor(p),0,size-1);
    uint record=word(data,width,(1+sourceHeight+cell.y)*width+cell.x);
    if (!record) {
        float2 artwork=clamp(p,.5,size-.5)+float2(0,1);
        return data.SampleLevel(samplerState,artwork/float2(width,height),0);
    }
    float determinant=cross2(dx,dy);
    if(abs(determinant)<1e-12) return 0;
    float strength=1;
#ifdef BLACKOUT_MATERIAL_PARAMETERS
    strength=1+materialParameters().x;
#endif
    // Integrate the same outline across a footprint measured in output pixels.
    float inv=1/(determinant*(strength>0 ? strength : 1)),area=0;
    uint count=word(data,width,record++);
    [loop] for(uint edge=0;edge<count;++edge) {
        float2 a=devicePoint(pointAt(data,width,record)-p,dx,dy,inv);
        float2 b=devicePoint(pointAt(data,width,record+1)-p,dx,dy,inv);
        float2 c=devicePoint(pointAt(data,width,record+2)-p,dx,dy,inv);
        record+=3;
        area+=curveCoverage(a,b,c,strength>0);
    }
    float coverage=saturate(abs(area));
#ifdef BLACKOUT_MATERIAL_PARAMETERS
    // Steepen partial coverage around the contour while preserving its midpoint.
    coverage=lerp(coverage,smoothstep(0,1,coverage),materialParameters().y);
#endif
    return float4(1,1,1,coverage);
}
)";
}
