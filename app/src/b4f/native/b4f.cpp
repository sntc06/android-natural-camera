#include "libraw.h"
#include <android/bitmap.h>
#include <android/log.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>

// AOSP external/dng_sdk/source/dng_render.cpp, dng_tone_curve_acr3_default.
static constexpr float acr[] = {
#include "acr.inc"
};
static_assert(std::size(acr)==1025);
using V=std::array<float,3>;
struct M {
    float a[3][3]{};
    V operator*(V v) const {
        V out{};
        for(int i=0;i<3;i++) for(int j=0;j<3;j++) out[i]+=a[i][j]*v[j];
        return out;
    }
    M operator*(const M& b) const {
        M out;
        for(int i=0;i<3;i++) for(int j=0;j<3;j++) for(int k=0;k<3;k++)
            out.a[i][j]+=a[i][k]*b.a[k][j];
        return out;
    }
    M inverse() const {
        M out;
        for(int i=0;i<3;i++)for(int j=0;j<3;j++){
            int u=(j+1)%3,v=(j+2)%3,x=(i+1)%3,y=(i+2)%3;
            out.a[i][j]=a[u][x]*a[v][y]-a[u][y]*a[v][x];
        }
        float det=(*this*out).a[0][0];
        if(!std::isfinite(det)||fabs(det)<1e-8)throw std::runtime_error("Invalid DNG matrix");
        for(auto& row:out.a) for(float& x:row)x/=det;
        return out;
    }
};
static float clamp01(float x){return std::clamp(x,0.f,1.f);}
static float kelvin(int tag){
    switch(tag){
        case 17: case 3:return 2856;
        case 23:return 5003;
        case 20: case 1:case 4:return 5503;
        case 22:case 11:return 7504;
        default:return 6504;
    }
}
static M cameraToXYZ(libraw_colordata_t& c,V neutral){
    auto &p=c.dng_color[0], &q=c.dng_color[1];
    auto valid=[](const libraw_dng_color_t& m){
        float sum=0;
        for(auto& row:m.forwardmatrix)for(int j=0;j<3;j++)sum+=fabs(row[j]);
        return sum>0;
    };
    bool first=valid(p),second=valid(q);
    if(!first&&!second)throw std::runtime_error("Missing ForwardMatrix");
    float w=first?0:1;
    M cal,forward,color;
    for(int step=0;step<=8;step++){
        auto mix=[w](float a,float b){return a+(b-a)*w;};
        for(int i=0;i<3;i++)for(int j=0;j<3;j++){
            auto cc=[&](const libraw_dng_color_t& m){
                return m.calibration[0][0]==0?float(i==j):m.calibration[i][j];
            };
            float gain=c.dng_levels.analogbalance[i];
            cal.a[i][j]=(gain>0?gain:1)*mix(cc(p),cc(q));
            forward.a[i][j]=mix(p.forwardmatrix[i][j],q.forwardmatrix[i][j]);
            color.a[i][j]=mix(p.colormatrix[i][j],q.colormatrix[i][j]);
        }
        float t1=kelvin(p.illuminant),t2=kelvin(q.illuminant);
        if(step==8||!first||!second||t1==t2)break;
        // Estimate CCT from camera neutral (McCamy), interpolate in reciprocal kelvin.
        V xyz=(cal*color).inverse()*neutral;
        float sum=xyz[0]+xyz[1]+xyz[2];
        float n=(xyz[0]-.332f*sum)/(.1858f*sum-xyz[1]);
        float t=((449*n+3525)*n+6823.3f)*n+5520.33f;
        if(!std::isfinite(t)||t<=0)break;
        w=clamp01((1/t-1/t1)/(1/t2-1/t1));
    }
    M inv=cal.inverse();
    V ref=inv*neutral;
    for(int i=0;i<3;i++){
        if(!(ref[i]>0))throw std::runtime_error("Invalid neutral");
        for(float& x:inv.a[i])x/=ref[i];
    }
    __android_log_print(ANDROID_LOG_INFO,"B4F","FM1=%.4f FM2=%.4f weight2=%.3f neutral=%.3f %.3f %.3f",
        p.forwardmatrix[0][0],q.forwardmatrix[0][0],w,neutral[0],neutral[1],neutral[2]);
    return forward*inv;
}
static constexpr M proToXYZ{{{.7976749,.1351917,.0313534},{.2880402,.7118741,.0000857},{0,0,.82521}}};
static constexpr M xyzToSRGB{{{3.1338561,-1.6168667,-.4906146},{-.9787684,1.9161415,.033454},{.0719453,-.2289914,1.4052427}}};
static float tone(float x){
    float a=clamp01(x)*1024;
    int k=std::min(1023,int(a));
    return acr[k]+(acr[k+1]-acr[k])*(a-k);
}
static V render(V rgb,float gain){
    // Approximate DNG exposure ramp with a 0.005 toe, preserving black.
    for(auto& x:rgb)x=clamp01((x*gain-.005f)/.995f);
    float lo=std::min({rgb[0],rgb[1],rgb[2]}),hi=std::max({rgb[0],rgb[1],rgb[2]});
    float a=tone(lo),s=hi>lo?(tone(hi)-a)/(hi-lo):0;
    for(float& x:rgb)x=a+(x-lo)*s;
    static const M out=xyzToSRGB*proToXYZ;
    return out*rgb;
}
extern "C" JNIEXPORT jobject JNICALL
Java_org_lineageos_aperture_utils_ForwardRaw_decode(JNIEnv* e,jobject,jstring file){
    try {
        auto raw=std::make_unique<LibRaw>();
        auto& d=raw->imgdata;
        auto& p=d.params;
        p.user_flip=0; p.output_color=0; p.user_qual=0; p.no_auto_bright=1;
        p.adjust_maximum_thr=0;
        for(auto& x:p.user_mul)x=1;
        auto path=e->GetStringUTFChars(file,nullptr);
        if(!path)return nullptr;
        int rc=raw->open_file(path);
        e->ReleaseStringUTFChars(file,path);
        if(rc||(rc=raw->unpack()))throw std::runtime_error(libraw_strerror(rc));
        if(d.idata.colors!=3)throw std::runtime_error("Requires RGB sensor");
        auto& levels=d.color.dng_levels;
        auto n=levels.asshotneutral;
        M transform=proToXYZ.inverse()*cameraToXYZ(d.color,{n[0],n[1],n[2]});
        float ev=levels.baseline_exposure;
        float gain=fabs(ev)<10?exp2f(ev):1;
        if((rc=raw->dcraw_process()))throw std::runtime_error(libraw_strerror(rc));
        auto crop=d.sizes.raw_inset_crops[0];
        int w=d.sizes.iwidth,h=d.sizes.iheight,x0=0,y0=0;
        if(crop.cwidth&&crop.cheight&&crop.cleft+crop.cwidth<=w&&crop.ctop+crop.cheight<=h){
            w=crop.cwidth;h=crop.cheight;x0=crop.cleft;y0=crop.ctop;
        }
        auto cls=e->FindClass("android/graphics/Bitmap");
        auto cfg=e->FindClass("android/graphics/Bitmap$Config");
        auto argb=e->GetStaticObjectField(cfg,e->GetStaticFieldID(cfg,"ARGB_8888","Landroid/graphics/Bitmap$Config;"));
        auto bitmap=e->CallStaticObjectMethod(cls,e->GetStaticMethodID(cls,"createBitmap","(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;"),w,h,argb);
        if(!bitmap)return nullptr;
        AndroidBitmapInfo info{};
        void* pixels;
        if(AndroidBitmap_getInfo(e,bitmap,&info)||AndroidBitmap_lockPixels(e,bitmap,&pixels))
            throw std::runtime_error("Bitmap lock failed");
        unsigned char gamma[65536];
        for(int i=0;i<65536;i++){
            float v=i/65535.f;
            gamma[i]=lroundf(255*(v<=.0031308f?12.92f*v:1.055f*powf(v,1/2.4f)-.055f));
        }
        for(int y=0;y<h;y++){
            auto dst=(unsigned char*)pixels+y*info.stride;
            auto src=d.image+(y+y0)*d.sizes.iwidth+x0;
            for(int x=0;x<w;x++){
                V v=transform*V{src[x][0]/65535.f,src[x][1]/65535.f,src[x][2]/65535.f};
                for(float c:render(v,gain))*dst++=gamma[int(clamp01(c)*65535+.5f)];
                *dst++=255;
            }
        }
        AndroidBitmap_unlockPixels(e,bitmap);
        return bitmap;
    }catch(const std::exception& ex){
        e->ThrowNew(e->FindClass("java/io/IOException"),ex.what());
        return nullptr;
    }
}
