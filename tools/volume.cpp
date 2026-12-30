// Offline close-up of the F7 burnout. Metres, seconds, X out of axle, Y up, Z rearwards.
// The density field is advected in 3D on a collocated grid. The cylinder and
// chassis cast shadows and block the flow. No sprite scaling or screen warps.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <omp.h>
#include <random>
#include <string>
#include <fstream>
using namespace std;
struct V {
    float x=0,y=0,z=0,d=0;
    V operator+(V b) const {return {x+b.x,y+b.y,z+b.z,d+b.d};}
    V operator-(V b) const {return {x-b.x,y-b.y,z-b.z,d-b.d};}
    V operator*(float k) const {return {x*k,y*k,z*k,d*k};}
    float dot(V b) const {return x*b.x+y*b.y+z*b.z;}
    float len() const {return sqrtf(dot(*this));}
    V norm() const {return *this*(1.f/(len()+1e-9f));}
    V cross(V b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
};
float sq(float x){return x*x;}
float sat(float x){return max(0.f,min(1.f,x));}
float smooth(float x){x=sat(x);return x*x*(3-2*x);}
template <class T> T mix(T a,T b,float t){return a+(b-a)*t;}
template <class T> T tri(const T *f,int H,int D,float x,float y,float z){
    T a=mix(mix(f[0],f[1],x),mix(f[H],f[H+1],x),y);
    T b=mix(mix(f[D],f[D+1],x),mix(f[D+H],f[D+H+1],x),y);
    return mix(a,b,z);
}
struct Noise {
    static const int M=64, S=65;
    vector<float> a;
    Noise():a(S*S*S){
        mt19937 rnd(571);
        for(int k=0;k<S;k++) for(int j=0;j<S;j++) for(int i=0;i<S;i++){
            int p=i+S*(j+S*k);
            a[p]=(i==M||j==M||k==M) ? a[(i%M)+S*((j%M)+S*(k%M))] : (rnd()%65536)/32768.f-1;
        }
    }
    float operator()(V q) const{
        int i=floorf(q.x),j=floorf(q.y),k=floorf(q.z);
        return tri(a.data()+(i&63)+S*((j&63)+S*(k&63)),S,S*S,
                   smooth(q.x-i),smooth(q.y-j),smooth(q.z-k));
    }
} noise;
V eye={1.12f,.165f,1.61f}, look={-.188f,.34f,.185f};
V aim=(look-eye).norm(),side=aim.cross({0,1,0}).norm(),up=side.cross(aim).norm();
constexpr V outlet={-.112f,.266f,.586f};
struct Shot{float time,wheel,heat,fire,length;};
constexpr float wheelRadius=.344f;
bool solid(V p){
    if(fabsf(p.x)<.158f && sq(p.y-.348f)+sq(p.z)<sq(wheelRadius-std::max(0.f,fabsf(p.x)-.122f)*.48f)) return true;
    if(p.z<.586f && p.z>.393f && sq(p.x+.11f)+sq(p.y-.269f)<.0088f) return true;
    return (p.z<.61f && p.z>.38f && p.y>.39f && p.x<.052f) || (p.z<.255f && p.x<-.165f && p.y>.15f);
}
struct Grid {
    int nx,ny,nz,N,X=1,Y,Z;
    float h,inv;
    V corner;
    vector<V> field,next,curl,color;
    vector<float> divergence,pressure,light,edge;
    vector<uint8_t> wall;
    Grid(int res):nx(int(1.22f*res)+2),ny(int(.81f*res)+2),nz(int(1.52f*res)+2),N(nx*ny*nz),Y(nx),Z(nx*ny),
        h(1.f/res),inv(res),corner{-.44f,-.5f/res,-.275f},field(N),next(N),curl(N),color(N),
        divergence(N),pressure(N),light(N),edge(N),wall(N){
        for(int k=0;k<nz;k++)for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
            int at=i+j*Y+k*Z;
            V p=pos(i,j,k);
            wall[at]=solid(p);
            edge[at]=smooth(min({i,nx-i-1,ny-j-1,k,nz-k-1})/float(.13f*res));
        }
        fprintf(stderr,"Flow %d x %d x %d\n",nx,ny,nz);
    }
    V pos(int i,int j,int k)const{return corner+V{i*h,j*h,k*h};}
    V sample(const vector<V>& grid,V q)const{
        q.x=min(nx-1.001f,max(.001f,q.x));q.y=min(ny-1.001f,max(1.f,q.y));q.z=min(nz-1.001f,max(.001f,q.z));
        int i=q.x,j=q.y,k=q.z;
        return tri(&grid[i+j*Y+k*Z],Y,Z,q.x-i,q.y-j,q.z-k);
    }
#define EACH _Pragma("omp parallel for schedule(static)") for(int k=1;k<nz-1;k++)for(int j=1;j<ny-1;j++)for(int i=1;i<nx-1;i++)
    void step(Shot in,float dt){
        float t=in.time, spin=sat(in.wheel), gas=sat(spin*2)*(.15f+.85f*sqrtf(in.heat));
        float ratio=dt*inv;
        float live=expf(-dt*(spin>.2f?.52f:1.95f));
        float w1=sinf(t*22.f),w2=sinf(t*37.f+1),w3=cosf(t*18.f-1);
        EACH {
            int a=i+j*Y+k*Z;
            if(wall[a]) continue;
            V p=pos(i,j,k);
            V q={(float)i,(float)j,(float)k};
            // Second-order backtrace on the moving flow.
            V vel=field[a];
            V dir=sample(field,q-vel*(ratio*.5f));
            V v=sample(field,q-dir*ratio);
            // Preserve scalar filaments that first-order advection diffuses away.
            if (v.d>.0005f) {
                V forward=sample(field,q+vel*ratio);
                float bound=max({vel.d,field[a-1].d,field[a+1].d,field[a-Y].d,field[a+Y].d,field[a-Z].d,field[a+Z].d});
                v.d=min(max(bound,v.d),max(.0f,v.d+.255f*(2*vel.d-forward.d-v.d)));
            }
            v.d*=live;
            v.d*=max(0.f,1.f-dt*(4.f*smooth((p.y-.31f)*4.5f)+1.72f*smooth((p.x-.33f)*3.56f)));
            v.y+=dt*(.51f*v.d-.95f*v.y);
            v.z+=dt*(.075f-.53f*v.z);
            v.x*=1-.42f*dt;
            if(spin>0 && p.x>-.22f && p.x<.345f && p.z<.49f && p.z>-.21f){
                const float r=sqrtf(sq(p.y-.348f)+sq(p.z));
                float contact=smooth((.28f-abs(p.x))/.16f)*smooth((.438f-r)/.095f)*smooth((r-.25f)/.075f);
                // Boundary layer follows the rotating tread, and separates at the shoulder.
                float strength=contact*spin*dt*9.4f;
                float speed=(2.52f+.55f*w3);
                v.y+=(speed*p.z-v.y)*strength;
                v.z+=(speed*(.348f-p.y)-v.z)*strength;
                v.x+=.17f*strength;
                if(p.y<.125f && p.z<.225f){
                    // Smoking contact patch and its lateral jet across the asphalt.
                    float bed=smooth((.185f-abs(p.x))/.055f)*smooth((.069f-abs(p.z-.129f))/.047f)*smooth((.059f-p.y)/.033f);
                    float walljet=smooth((.064f-abs(p.x-.18f))/.041f)*smooth((.13f-abs(p.z-.053f))/.055f)*smooth((.093f-p.y)/.057f);
                    float amt=max(bed,walljet*.75f);
                    if(amt>.001f){
                        float roll=noise(p*18.f+V{0,1.1f*t,-4.7f*t});
                        float gust=noise(p*24.f+V{1.5f*t,0,-6.5f*t});
                        float add=amt*gas*(.95f+.39f*roll+.26f*gust+.1f*w1);
                        v.d=min(2.3f,v.d+dt*31.f*add);
                        float f=sat(amt*spin*dt*62);
                        v.x=mix(v.x,.11f+.22f*w1+.53f*roll+.31f*walljet,f);
                        v.y=mix(v.y,.045f+.18f*w3+.15f*walljet+.53f*gust,f);
                        v.z=mix(v.z,1.86f+.29f*w2+.64f*roll-.5f*walljet,f);
                    }
                }
            }
            if(p.y<.29f && p.z>0 && spin>.04f){
                float jet=smooth((.41f-abs(p.x-.065f))/.19f)*smooth((.227f-p.y)*6.f);
                float drift=dt*spin*jet*(1-.71f*smooth((p.x-.09f)*9.f)*smooth((.35f-p.z)*8.f))*smooth((1.20f-p.z)*1.7f)*(4.37f+w3);
                float fan=.28f*min(1.f,p.x*5)+.13f*sinf(19*p.z+6*t);
                v.z+=drift*(1.51f+.25f*w2-1.24f*p.z-v.z);
                v.x+=drift*(fan-v.x);
                v.y-=drift*(v.y-.044f);
            }
            if(spin>.02f && p.y<.42f && p.x>.145f && p.x<.50f && p.z<.32f) {
                float wake=smooth((.135f-abs(p.x-.235f))/.079f)*smooth((.14f-abs(p.z-.097f))/.091f);
                float whorl=noise(p*12.f+V{1.72f*t,-2.85f*t,-.91f*t});
                float f=dt*spin*7.9f*wake*smooth((.407f-p.y)*3.78f);
                v.y+=f*(.74f+.39f*whorl+.23f*w1-v.y);
                v.x+=f*(.205f-.9f*p.y+.4f*whorl-v.x);
                v.z+=f*(.365f+.18f*w3-.62f*p.y-v.z);
                if(p.y<.09f) v.d+=dt*gas*wake*6.f*(.09f-p.y)*10.f;
            }
            if (v.d>.01f && p.y<.45f){
                V nn=p*13.f-V{.61f*t,1.45f*t,4.42f*t};
                v.x+=dt*1.61f*noise(nn+V{9.15f,9.1f,4.71f});
                v.z+=dt*1.66f*noise(nn+V{21.1f,5.73f,8.21f});
                v.y+=dt*2.25f*noise(nn);
            }
            if(in.fire>0 && p.z>.61f && p.x<.42f) {
                float thrust=smooth((.235f-abs(p.y-.269f))/.17f)*smooth((.414f-abs(p.x+.08f))/.24f)*in.fire;
                v.z+=dt*9.9f*thrust;
                v.d*=max(0.f,1.f-dt*thrust*4.f);
            }
            if(p.y<.25f)v.y=max(v.y,-p.y*19);
            if(j==1) v.y=max(0.f,v.y);
            if(edge[a]<1) v.d*=.72f+.28f*edge[a];
            next[a]=v;
        }
        field.swap(next);
        EACH {
            int a=i+j*Y+k*Z;
            if(wall[a]) continue;
            V u=field[a+1]-field[a-1], v=field[a+Y]-field[a-Y], w=field[a+Z]-field[a-Z];
            V spin={v.z-w.y,w.x-u.z,u.y-v.x};
            spin.d=spin.len();
            curl[a]=spin;
        }
        EACH {
            int a=i+j*Y+k*Z;
            if(wall[a]) continue;
            V n={curl[a+1].d-curl[a-1].d,curl[a+Y].d-curl[a-Y].d,curl[a+Z].d-curl[a-Z].d};
            V v=field[a]+n.norm().cross(curl[a])*(dt*10.7f);
            v=v*(min(1.f,2.45f/(v.len()+.0001f)));
            if(j==1) v.y=max(0.f,v.y);
            field[a]=v;
        }
        EACH {
            int a=i+j*Y+k*Z;
            if(wall[a]) continue;
            divergence[a]=-.5f*(field[a+1].x-field[a-1].x+field[a+Y].y-field[a-Y].y+field[a+Z].z-field[a-Z].z);
            pressure[a]*=.48f;
        }
        // Red-black Poisson iteration. Moving air can leave at the box edges.
        for(int it=0;it<7;it++) for(int b=0;b<2;b++){
            #pragma omp parallel for schedule(static)
            for(int k=1;k<nz-1;k++)for(int j=1;j<ny-1;j++)for(int i=1+((k+j+b)&1);i<nx-1;i+=2){
                int a=i+j*Y+k*Z;
                if(wall[a]) continue;
                float center=pressure[a];
                float sum=divergence[a]+pressure[a-1]+pressure[a+1]+pressure[a-Y]+pressure[a+Y]+pressure[a-Z]+pressure[a+Z];
                int neighbors=6-wall[a+1]-wall[a-1]-wall[a-Y]-wall[a+Y]-wall[a-Z]-wall[a+Z]-(j==1);
                pressure[a]=mix(center,sum/max(1,neighbors),1.46f);
            }
        }
        EACH {
            int a=i+j*Y+k*Z;
            if(wall[a]) continue;
            V& v=field[a];
            auto pr=[&](int index){return wall[index]?pressure[a]:pressure[index];};
            v.x-=(pr(a+1)-pr(a-1))*.5f;
            v.y-=(pr(a+Y)-(j==1?pressure[a]:pr(a-Y)))*.5f;
            v.z-=(pr(a+Z)-pr(a-Z))*.5f;
            if(wall[a-1])v.x=max(0.f,v.x);
            if(wall[a+1])v.x=min(0.f,v.x);
            if(wall[a-Y]||j==1)v.y=max(0.f,v.y);
            if(wall[a+Y])v.y=min(0.f,v.y);
            if(wall[a-Z])v.z=max(0.f,v.z);
            if(wall[a+Z])v.z=min(0.f,v.z);
        }
    }
    // Approximate single scattering in the cool key light and hot exhaust.
    void shade(Shot in){
        for(int j=ny-2;j>=1;j--)for(int k=1;k<nz-1;k++)for(int i=1;i<nx-1;i++){
            int a=i+j*Y+k*Z;
            int b=a+Y;
            float overhead=mix(mix(light[b],light[b+1],.54f),mix(light[b+Z],light[b+Z+1],.54f),.41f);
            light[a]=overhead+h*(wall[a]?2.6f:field[a].d*7.8f);
        }
        EACH {
            int a=i+j*Y+k*Z;
            float rho=field[a].d*edge[a];
            rho*=smooth((rho-.016f)/.24f);
            rho*=.42f+.58f*smooth((.38f-pos(i,j,k).y)*4.9f);
            rho*=1.f-.64f*smooth((pos(i,j,k).z-.71f)*2.2f);
            rho*=1.f-.36f*smooth((pos(i,j,k).z-.575f)*4.7f)*smooth((pos(i,j,k).y-.1f)*9.f);
            color[a]={};
            if(rho<.00055f)continue;
            V p=pos(i,j,k);
            float lit=expf(-light[a]), ground=smooth(p.y*6.f);
            float base=(.322f+.115f*ground+.526f*lit);
            float ambient=(1-ground)*.048f;
            V b={base*.957f+ambient,base*.982f,base*1.044f};
            float da=(p-(outlet+V{-.004f,-.018f,.174f})).dot(p-(outlet+V{-.004f,-.018f,.174f}));
            float db=(p-outlet).dot(p-outlet);
            b=b+V{1,.425f,.105f}*(in.fire*.009f/(da+.023f))+V{.133f,.432f,1.f}*(in.fire*.002f/(db+.0074f));
            float warm=.012f*expf(-12*(sq(p.x)+sq(p.y-.45f)+sq(p.z-.52f)));
            b.x+=warm;
            b=b*rho;
            b.d=rho;
            color[a]=b;
        }
    }
    // Clip the volume against the opaque objects of the Bloodshot scene.
    float depth(V ray, float far)const{
        if(ray.y<-.0001f)far=min(far,-eye.y/ray.y);
        auto cylinder=[&](float a,float b,float c,float axis,float origin,float lo,float hi){
            float d=b*b-a*c; if(d<0)return;
            float t0=(-b-sqrtf(d))/a, t1=(-b+sqrtf(d))/a;
            float e0=(hi-origin)/axis,e1=(lo-origin)/axis;
            if(e0>e1)swap(e0,e1);
            float q=max(t0,e0);if(q>0&&q<min(t1,e1))far=min(far,q);
        };
        const float y=eye.y-.348f;
        cylinder(sq(ray.y)+sq(ray.z),y*ray.y+eye.z*ray.z,sq(eye.z)+sq(y)-sq(.344f),ray.x,eye.x,-.128f,.128f);
        cylinder(sq(ray.y)+sq(ray.z),y*ray.y+eye.z*ray.z,sq(eye.z)+sq(y)-sq(.319f),ray.x,eye.x,-.158f,.159f);
        V p=eye-outlet;
        cylinder(sq(ray.y)+sq(ray.x),p.y*ray.y+p.x*ray.x,sq(p.x)+sq(p.y)-sq(.094f),ray.z,p.z,-.185f,.001f);
        float f=(.606f-eye.z)/ray.z;
        V bumper=eye+ray*f;
        if(bumper.x<.049f&&bumper.y>.39f)far=min(far,f);
        return far;
    }
    void draw(int w,int hgt,Shot in,vector<uint8_t>& out){
        shade(in);
        float focus=hgt*.5f/tanf(24.2f*3.141593f/360);
        V end=corner+V{(nx-1)*h,(ny-1)*h,(nz-1)*h};
        #pragma omp parallel for schedule(dynamic,4)
        for(int y=0;y<hgt;y++)for(int x=0;x<w;x++){
            V ray=(aim+side*((x+.5f-w*.5f)/focus)+up*((hgt*.5f-y-.5f)/focus)).norm();
            float start=max((end.x-eye.x)/ray.x,(end.z-eye.z)/ray.z);
            float stop=min((corner.x-eye.x)/ray.x,(corner.z-eye.z)/ray.z);
            if(ray.y>.0001f)stop=min(stop,(end.y-eye.y)/ray.y);
            stop=depth(ray,stop);
            float stride=h*.74f, dt=stride*inv;
            float jitter=(((x*43u+y*71u+73u)*(x*11u+y*17u+1))&255u)/256.f;
            float t=start+jitter*stride;
            V q=(eye+ray*t-corner)*inv;
            V delta=ray*dt;
            V sum;
            float tr=1.f;
            while(t<stop && tr>.009f){
                int i=q.x,j=max(1.f,q.y),k=q.z;
                if(i<1 || i>nx-3 || j>ny-2 || k<1 || k>nz-3){t+=stride;q=q+delta;continue;}
                int a=i+j*Y+k*Z;
                V s=tri(&color[a],Y,Z,q.x-i,max(0.f,q.y-j),q.z-k);
                if (field[a].d>.008f) {
                    float u=in.time;
                    V n0=(corner+q*h)*9.74f-V{.84f*u,1.86f*u,4.81f*u};
                    V n1=n0*2.37f+V{.4f*u,1.1f*u,3.96f*u};
                    V d0={noise(n0),noise(n0+V{3.4f,15.3f,2.f}),noise(n0+V{18.4f,21.6f,9.7f})};
                    V d1={noise(n1),noise(n1+V{5.4f,34.3f,23.7f}),noise(n1+V{3.4f,1.5f,12.2f})};
                    V warped=q+(d0*.031f+d1*.017f)*(inv*smooth((field[a].d-.008f)*19.f));
                    s=sample(color,warped);
                }
                if(s.d>.002f){
                    // Fine-scale extinction follows the ground jet and rising smoke.
                    V world=corner+q*h;
                    float u=in.time;
                    V nn=world*24.f-V{.89f*u,3.8f*u,6.2f*u};
                    float rough=noise(nn)*.55f+noise(nn*2.4f+V{1,3.2f*u,9.2f*u})*.33f+noise(nn*4.8f)*.2f;
                    float extinction=8.8f*max(.04f,1+rough*1.12f);
                    float weight=extinction*stride/(1+extinction*stride*s.d*.5f);
                    sum=sum+s*(tr*weight);
                    tr*=max(0.f,1-weight*s.d);
                }
                t+=stride;
                q=q+delta;
            }
            int o=(y*w+x)*4;
            out[o]=int(sat(sum.x)*255+.5f);out[o+1]=int(sat(sum.y)*255+.5f);out[o+2]=int(sat(sum.z)*255+.5f);out[o+3]=int(sat(1-tr)*255+.5f);
        }
    }
};
#ifndef REV88_VOLUME_LIBRARY
int main(int argc,char **argv){
    if(argc!=7 && argc!=8){
        fprintf(stderr,"usage: volume directory sequence resolution width height stride [first]\n");
        return 2;
    }
    string folder=argv[1];
    ifstream input(argv[2]);
    int res=atoi(argv[3]),w=atoi(argv[4]),h=atoi(argv[5]);
    int skip=atoi(argv[6]),first=argc>7?atoi(argv[7]):0;
    if(!input || res<8 || res>192 || w<1 || h<1 || w>4096 || h>4096 || skip<1 || first<0){
        fprintf(stderr,"Missing sequence or invalid volume dimensions or frame range\n");
        return 2;
    }
    double begin=omp_get_wtime();
    Grid grid(res);
    vector<uint8_t> pixels(w*h*4);
    Shot s;
    int frame=0;
    bool begun=false;
    while(input>>ws && !input.eof()){
        if(!(input>>s.time>>s.wheel>>s.heat>>s.fire>>s.length) ||
           s.time<0 || s.time>3600 || s.heat<0 || s.heat>1 || s.fire<0 || s.fire>2){
            fprintf(stderr,"Invalid sequence frame %d\n",frame);
            return 2;
        }
        if(s.wheel>.01f)begun=true;
        if(begun)grid.step(s,1.f/60);
        if(frame>=first && frame%skip==0){
            if(begun)grid.draw(w,h,s,pixels);
            char name[32];
            snprintf(name,sizeof name,"/%04d.rgba",frame);
            string dest=folder+name;
            ofstream out(dest,ios::binary);
            out.write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
            out.close();
            if(!out){
                fprintf(stderr,"Unable to write %s\n",dest.c_str());
                return 3;
            }
        }
        if(frame%30==0)fprintf(stderr,"frame %d at %.2f sec\n",frame,omp_get_wtime()-begin);
        frame++;
    }
    fprintf(stderr,"%d frames in %.2f sec\n",frame,omp_get_wtime()-begin);
    return frame<=first;
}
#endif
