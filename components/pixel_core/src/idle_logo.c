#include "idle_logo.h"
#include <math.h>

typedef struct { float x,y,z; } Point3;
typedef struct { int x,y; } ScreenPoint;
typedef struct { float cy,sy,cp,sp,x,y; } View;

static ScreenPoint project(const View *v,Point3 p) {
    float x=v->cy*p.x+v->sy*p.z;
    float z=v->cy*p.z-v->sy*p.x;
    float y=v->cp*p.y-v->sp*z;
    float scale=112/(112-(v->sp*p.y+v->cp*z));
    return (ScreenPoint){(int)lroundf(v->x+x*scale),(int)lroundf(v->y+y*scale)};
}
static void edge(Renderer *r,ScreenPoint a,ScreenPoint b) {
    px_line(r,a.x,a.y,b.x,b.y);
}
static void wordmark(Renderer *r,const View *v,float side) {
    static const char rows[][32]={
        "##..###.#.#.###.#.......###.###",
        "#.#..#..#.#.#...#.........#...#",
        "##...#...#..##..#...###..##.###",
        "#....#..#.#.#...#.........#.#..",
        "#...###.#.#.###.###.....###.###",
    };
    for (int row=0;row<5;++row) {
        float y=(row-2)*3.2f;
        for (int col=0;col<31;) {
            if (rows[row][col]!='#') { ++col; continue; }
            int start=col++;
            while (rows[row][col]=='#') ++col;
            float left=((start-15)*1.9f-0.9f)*side;
            float right=((col-16)*1.9f+0.9f)*side;
            for (int stroke=-2;stroke<=2;++stroke) {
                float scan=y+stroke*0.72f;
                edge(r,project(v,(Point3){left,scan,5*side}),
                       project(v,(Point3){right,scan,5*side}));
            }
        }
    }
}
void px_idle_logo(Renderer *r,uint64_t elapsed_us) {
    static const Point3 corners[]={
        {-35,-12, 5},{35,-12, 5},{35,12, 5},{-35,12, 5},
        {-35,-12,-5},{35,-12,-5},{35,12,-5},{-35,12,-5},
    };
    static const uint8_t faces[][4]={
        {0,1,2,3},{5,4,7,6},{4,0,3,7},{1,5,6,2},{4,5,1,0},{3,2,6,7},
    };
    const float turn=6.2831853f;
    float yaw=turn*(elapsed_us%8000000u)/8000000.0f;
    float drift=turn*(elapsed_us%23000000u)/23000000.0f;
    float pitch=0.26f+0.16f*sinf(yaw);
    View v={cosf(yaw),sinf(yaw),cosf(pitch),sinf(pitch),
            64+12*sinf(drift),32+5*cosf(drift)};
    ScreenPoint points[8];
    for (unsigned i=0;i<8;++i) points[i]=project(&v,corners[i]);
    for (unsigned i=0;i<sizeof faces/sizeof faces[0];++i) {
        const uint8_t *face=faces[i];
        ScreenPoint a=points[face[0]], b=points[face[1]], c=points[face[2]];
        if ((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x)<=0) continue;
        for (unsigned j=0;j<4;++j) edge(r,points[face[j]],points[face[(j+1)%4]]);
        if (i<2) wordmark(r,&v,i==0?1.0f:-1.0f);
    }
}
