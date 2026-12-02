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
float lineArea(float2 a,float2 b) {
    float2 v=b-a;
    if (abs(v.y)<1e-8) return 0;
    float y0=clamp(a.y,-.5,.5), y1=clamp(b.y,-.5,.5);
    if (y0==y1) return 0;
    float x0=a.x+(y0-a.y)*v.x/v.y+.5, x1=a.x+(y1-a.y)*v.x/v.y+.5;
    float lo=min(x0,x1), hi=max(x0,x1);
    if (lo>=1) return y1-y0;
    if (hi<=0) return 0;
    if (hi-lo<1e-5) return (y1-y0)*saturate(.5*(lo+hi));
    float left=saturate(lo), right=saturate(hi);
    return (y1-y0)*((right-left)*.5*(right+left)+max(0,hi-1))/(hi-lo);
}
float curveArea(float2 a,float2 b,float2 c) {
    float2 lo=min(a,min(b,c)),hi=max(a,max(b,c));
    if(hi.x<=-.5 || hi.y<=-.5 || lo.y>=.5) return 0;
    if(lo.x>=.5) return clamp(c.y,-.5,.5)-clamp(a.y,-.5,.5);
    float2 bend=a-2*b+c;
    // A quadratic deviates from a chord by |bend|/(4*n*n) device pixels.
    int steps=(int)clamp(ceil(sqrt(4*length(bend))),1,128);
    float area=0;
    float2 last=a;
    [loop] for(int n=1;n<=steps;++n) {
        float t=(float)n/steps;
        float2 next=a+t*(2*(b-a)+t*bend);
        area+=lineArea(last,next);
        last=next;
    }
    return area;
}
float4 sampleMaterial(Texture2D data, SamplerState samplerState,float2 uv) {
    uint width,height;
    data.GetDimensions(width,height);
    uint sourceHeight=word(data,width,0);
    float2 size=float2(width,sourceHeight),p=uv*size;
    float2 dx=ddx(p),dy=ddy(p);
    uint2 cell=(uint2)clamp(floor(p),0,size-1);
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
        area+=curveArea(a,b,c);
    }
    float coverage=saturate(abs(area));
    return float4(1,1,1,strength>0 ? coverage : step(.5,coverage));
}
)";
}
