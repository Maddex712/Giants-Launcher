#pragma once
#include <SDL3/SDL.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <fstream>

// The launcher uses SDL's 2D renderer. A small depth buffer is only redrawn on
// rotation. Positions and triangles come directly from the disc's skin buffers.
namespace launcher_ui {
struct GiantsMesh {
    struct Point { float x,y,z; };
    static constexpr int W=768,H=640;
    int id=-1;
    float yaw=0, last=-100;
    static constexpr float pitch=.23f;
    SDL_Texture* texture=nullptr;
    std::vector<Point> points;
    std::vector<unsigned> indices;
    void load(int type,const std::string& path) {
        if(type==id) return;
        id=type; points.clear(); indices.clear(); last=-100;
        std::ifstream f(path,std::ios::binary);
        std::vector<Point> verts;
        std::vector<unsigned> faces;
        while(f && f.peek()!=EOF) {
            uint32_t n=0,m=0;
            f.read((char*)&n,4); f.read((char*)&m,4);
            if(!f||!n||n>65535||m>180000||!m||m%3||verts.size()+n>50000||faces.size()+m>240000) return;
            unsigned base=verts.size();
            verts.resize(base+n);
            f.read((char*)(verts.data()+base),12*n);
            std::vector<uint16_t> idx(m);
            f.read((char*)idx.data(),2*m);
            if(!f)return;
            for(auto k:idx) {if(k>=n)return; faces.push_back(base+k);}
        }
        if(verts.empty())return;
        float lo=60,hi=-60,radius=0;
        for(auto v:verts) {
            if(!(std::abs(v.x)<60&&std::abs(v.y)<60&&std::abs(v.z)<60))return;
            lo=std::min(lo,v.y);hi=std::max(hi,v.y);
            radius=std::max(radius,std::hypot(v.x,v.z));
        }
        if(hi-lo<.01f)return;
        float scale=std::min((W-28)/(2*radius+.001f),(H-46)/(hi-lo));
        for(auto& v:verts) v={scale*v.x,scale*(v.y-(lo+hi)/2),scale*v.z};
        points.swap(verts);indices.swap(faces);
    }
    SDL_Texture* draw(SDL_Renderer* renderer) {
        if(points.empty())return nullptr;
        if(!texture) {
            texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,W,H);
            if(!texture)return nullptr;
            SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
        }
        if(last==yaw)return texture;
        last=yaw;
        float s=std::sin(yaw),c=std::cos(yaw);
        std::vector<Point> p;
        float ct=std::cos(pitch),st=std::sin(pitch);
        float xmin=W,xmax=-W,ymin=H,ymax=-H;
        for(auto v:points){
            float z=c*v.z-s*v.x,x=c*v.x+s*v.z,y=st*z-ct*v.y;
            p.push_back({x,y,ct*z+st*v.y});
            xmin=std::min(xmin,x);xmax=std::max(xmax,x);
            ymin=std::min(ymin,y);ymax=std::max(ymax,y);
        }
        float fit=std::min((W-42)/(xmax-xmin+.01f),(H-110)/(ymax-ymin+.01f));
        for(auto& v:p)v={W/2+fit*(v.x-(xmin+xmax)/2),H-98+fit*(v.y-ymax),fit*v.z};
        std::vector<float> depth(W*H,-1e5f);
        std::vector<uint32_t> img(W*H);
        for(size_t i=0;i<indices.size();i+=3) {
            auto a=p[indices[i]],b=p[indices[i+1]],d=p[indices[i+2]];
            float ux=b.x-a.x,uy=b.y-a.y,uz=b.z-a.z,vx=d.x-a.x,vy=d.y-a.y,vz=d.z-a.z;
            float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
            if(std::abs(nz)<.01f)continue;
            float light=std::clamp((-.52f*nx-.72f*ny+.46f*nz)*(nz<0?-1:1)/std::sqrt(nx*nx+ny*ny+nz*nz),-.35f,1.f);
            float t=(light+.35f)/1.35f;
            uint32_t col=IM_COL32(int(19+207*t*t),int(50+194*t),int(88+167*t),255);
            int x0=std::max(0,int(std::min({a.x,b.x,d.x}))),x1=std::min(W-1,int(std::max({a.x,b.x,d.x})));
            int y0=std::max(0,int(std::min({a.y,b.y,d.y}))),y1=std::min(H-1,int(std::max({a.y,b.y,d.y})));
            for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                float q=((x-a.x)*vy-(y-a.y)*vx)/nz,r=((y-a.y)*ux-(x-a.x)*uy)/nz;
                if(q<0||r<0||q+r>1) continue;
                int k=y*W+x;
                float z=a.z+q*uz+r*vz;
                if(z>depth[k]){depth[k]=z;img[k]=col;}
            }
        }
        SDL_UpdateTexture(texture,nullptr,img.data(),W*4);
        return texture;
    }
};
}
