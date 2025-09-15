#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>        //to make window floating.
#include <X11/cursorfont.h>  // for predefined cursor shapes

#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>

    // Colors: basic RGB encoded in 24-bit (0xRRGGBB)
#define  red     0xff0000
#define  green   0x00ff00
#define  blue    0x0000ff
#define  yellow  0xffff00
#define  orange  0xff8000
#define  purple  0xff00ff
#define  cyan    0x00ffff
#define  black   0x000000


void Draw(int x, int y);
void MakeFloating(Display *dpy, Window win);
void DrawText();

Display *d;
Window w;
GC gc;
int s;

float xrot = 0.0;
float yrot = 0.0;
float xvel = 0.0f;
float yvel = 0.0f;
const float dxr = 0.05f;
const float dyr = 0.05f;

float friction = 0.95f;  // Controls how quickly rotation slows

const int width = 400;
const int height = 300;

int running = 1;

int main(void)
{
    srand(time(NULL));
    d = XOpenDisplay(NULL);
    if(!d) return 1;

    s = DefaultScreen(d);

    w = XCreateSimpleWindow(
        d,                      // Display connection
        RootWindow(d, s),       // Parent: root window of the screen
        950, 650,               // x, y position on screen
        width, height,          // width, height
        1,                      // Border width
        BlackPixel(d, s),       // Border color
        BlackPixel(d, s)        // Background color
    );
    XStoreName(d,w, "Why, thats a cube in space!");
    Cursor drag_cursor = XCreateFontCursor(d, XC_fleur);
    XDefineCursor(d, w, drag_cursor);

    MakeFloating(d,w);
    XSelectInput(
        d,w, ExposureMask
        | KeyPressMask 
        | PointerMotionMask 
        | ButtonPressMask
        | ButtonReleaseMask
    );

    XMapWindow(d,w);

    gc = XCreateGC(d, w, 0, NULL);

    XEvent e;
    while (running) {
        while (XPending(d)) {
            XNextEvent(d, &e);

            if (e.type == Expose)
                Draw(0, 0);

            if (e.type == MotionNotify)
                DrawText(e.xmotion.x, e.xmotion.y);

            if (e.type == KeyPress) {
                KeySym sym = XLookupKeysym(&e.xkey, 0);
                if (sym == XK_Escape) running=0;
                if (sym == XK_Left)  yvel -= dyr;
                if (sym == XK_Right) yvel += dyr;
                if (sym == XK_Up)    xvel -= dxr;
                if (sym == XK_Down)  xvel += dxr;
            }
        }
        // Apply inertia and rotate
        xrot += xvel;
        yrot += yvel;
        xvel *= friction;
        yvel *= friction;

        Draw(0, 0); // Redraw the scene even when idle

        usleep(16000); // ~60 FPS (16ms delay)
    }
    
    XCloseDisplay(d);
    return 0;
}


void MakeFloating(Display *dpy, Window win)
{
    // Set _NET_WM_WINDOW_TYPE to _NET_WM_WINDOW_TYPE_DIALOG
    Atom wm_state = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
    Atom wm_type_dialog = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DIALOG", False);
    XChangeProperty(dpy, win, wm_state, XA_ATOM, 32, PropModeReplace,
                    (unsigned char *)&wm_type_dialog, 1);

    XSetTransientForHint(dpy, win, RootWindow(dpy, DefaultScreen(dpy)));
}

int Rot(int *v, int *p, double ang, char axis)
{
    int a,b;
    switch(axis)
    {
        case 'z': 
            a = 0; 
            b = 1;
            break;

        case 'y':
            a = 0;
            b = 2;
            break;
        
        case 'x':
            a = 1;
            b = 2;
            break;

        default:
            return 0;
    }

    int buffer;
    buffer = p[a] + (v[a]-p[a]) * cos(ang) - (v[b]-p[b])*sin(ang);
    v[b] = p[b] + (v[a]-p[a]) * sin(ang) + (v[b]-p[b])*cos(ang);
    v[a] = buffer;

    return 1;
}

XPoint space[42];
int space_set = 0;
void DrawSpace(void)
{
    XClearWindow(d,w);
    XSetForeground(d, gc, WhitePixel(d,s));
    int x,y;
    if(!space_set) //initialise
    {
        for(int star=0; star < 42; star++)
        {
            space[star].x = rand() % (width);
            space[star].y = rand() % (height);
        }
        space_set = 1;
    }

    for(int star=0; star < 42; star++)
    {
        XDrawPoint(d,w,gc, space[star].x,space[star].y); //draw stars
    }
}


typedef struct {
    int indices[4];  // indices to proj[]
    double zavg;     // average Z for sorting
    unsigned int color;
} Quad;

int compare_faces(const void* a, const void* b) {
    Quad *f1 = (Quad *)a;
    Quad *f2 = (Quad *)b;
    return (f1->zavg < f2->zavg) ? 1 : -1;  // descending
}

void Draw(int x, int y)
{
    DrawSpace();
    int center[3] = {width/2, height/2, 150};
        // Set color and draw a line
    XSetForeground(d, gc, red);
    int near = 40; // z of screen

    const int model[8][3] = {
        {150,100,100},{250,100,100},{250,200,100},{150,200,100},
        {150,100,200},{250,100,200},{250,200,200},{150,200,200},
    };

    int point[8][3];
    memcpy(point, model, sizeof(point));

    Quad faces[6] = {
        {{0,1,2,3},0, 0x00008B},
        {{4,5,6,7},0, 0x0011A0},
        {{0,4,7,3},0, 0x0022B5},
        {{1,5,6,2},0, 0x3355CC},
        {{0,4,5,1},0, 0x6699E0},
        {{3,7,6,2},0, 0x99CCF2},
    };
    const int np  = sizeof(point)/sizeof(point[0]); //size of point array
    const int nf  = sizeof(faces)/sizeof(faces[0]); //size of index array
    const int vface = 4; //num vertices in face

    int proj[np][2]; //2d projection

    for(int p = 0; p < np; p++)
    {

        if (point[p][2] <= 0 ) //avoid division by 0
            continue;
        
        Rot(point[p], center, (float)xrot, 'x'); 
        Rot(point[p], center, (float)yrot, 'y'); 

        proj[p][0] =  center[0] + (int)round( (double)(point[p][0] - center[0]) / point[p][2] * near); 
        proj[p][1] =  center[1] + (int)round( (double)(point[p][1] - center[1]) / point[p][2] * near); 

    }
    //average zs
    for (size_t f = 0; f < nf; f++)
    {
        int total = 0;
        for(size_t i = 0; i < vface; i++)
            total += point[faces[f].indices[i]][2];
        faces[f].zavg = total / vface;
    }
    //sort according to avg z - painter's algorithm
    qsort(faces, nf, sizeof(Quad), compare_faces);

    int i1,i2;
    
    for(int f = 0; f < nf; f++)
    {
        XPoint face[vface];
        for(int i = 0; i < vface; i++)
        {
            int p = faces[f].indices[i];
            face[i].x = proj[p][0];
            face[i].y = proj[p][1];
        }
        
        XSetForeground(d, gc, faces[f].color);
        XFillPolygon(d, w, gc, face, vface, Convex, CoordModeOrigin);
    }
}

void DrawText(int x, int y)
{
    // Text
    XSetForeground(d, gc, black);
    char *msg;
    asprintf(&msg, "Mouse: %d, %d", x,y);
    XDrawString(d, w, gc, 10, 10, msg, strlen(msg));
    free(msg);
}
