#include "../src/Random.h"

// Fixed storage avoids a browser allocator. Each WebAssembly instance owns one run.
static unsigned char cells[2][500*500];
static int n, day, active, seed;
static bool locked;

extern "C" unsigned char* start(int size, int key, double coverage) {
    if (size < 4 || size > 500) return nullptr;
    n = size;
    seed = key;
    day = active = 0;
    locked = false;
    auto grid = cells[0];
    for (int i=0; i<n*n; ++i)
        grid[i] = random01(seed,0,i,2)<coverage ? 3 : 0;
    // Same ten smallest susceptible (hash, index) pairs as the native initializer.
    for (int j=0;j<10;++j) {
        int best = -1;
        uint64_t rank = 0;
        for (int i=0;i<n*n;++i) if (!grid[i]) {
            auto h = randomHash(seed,0,i,3);
            if (best<0 || h<rank) { best=i; rank=h; }
        }
        if (best<0) break;
        grid[best]=1;
        ++active;
    }
    return grid;
}

// Infected ages use 1, 5, 6, ... 10. States 2–4 are recovered, vaccinated, dead.
extern "C" unsigned char* buffer(int index) { return cells[index]; }

// Both the serial engine and browser workers execute this same cell rule.
extern "C" int region(int n, int key, int t, double beta,
                      int top, int bottom, int left, int right, int stride,
                      int source) {
    auto cur=cells[source];
    auto out=cells[1-source];
    int infected=0;
    double probability[9]={};
    for(int i=1;i<=8;++i) probability[i]=1-(1-probability[i-1])*(1-beta);
    for (int r=top;r<bottom;r+=stride) {
      for (int i=r*n+left;i<r*n+right;++i) {
        int state=cur[i];
        if (!state) {
            int count=0;
            for(int y=i/n-1;y<=i/n+1;++y)
                for(int x=i%n-1;x<=i%n+1;++x)
                    if(x>=0 && x<n && y>=0 && y<n) {
                        int v=cur[y*n+x];
                        count+=v==1 || v>=5;
                    }
            if(count && random01(key,t,i,0)<probability[count]) state=1;
        } else if(state==10) state=random01(key,t,i,1)<.01 ? 4 : 2;
        else if(state==1) state=5;
        else if(state>=5) ++state;
        out[i]=state;
        infected+=state==1 || state>=5;
      }
    }
    return infected;
}

extern "C" unsigned char* step(double beta, int lockdown) {
    if (active > .02*n*n) locked=true;
    if (active < .005*n*n) locked=false;
    if (lockdown && locked) beta *= .3;
    active=region(n,seed,day+1,beta,0,n,0,n,1,day%2);
    ++day;
    return cells[day%2];
}
