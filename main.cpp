#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "include/Camera.h"
#include "include/Shader.h"

namespace {
constexpr int MAP_W = 21, MAP_H = 21;
constexpr float CELL = 4.0f, WALL_H = 3.2f, EYE_H = 1.65f, PLAYER_RADIUS = 0.28f;
GLFWwindow* window = nullptr;
Camera camera(glm::vec3(CELL, EYE_H, CELL), glm::vec3(0, 1, 0), -90.0f, 0.0f);
bool maze[MAP_H][MAP_W]{};
int startX = 1, startZ = 1, rampX = 3, rampZ = 1;
float lastX = 640.0f, lastY = 360.0f, deltaTime = 0.0f, lastFrame = 0.0f;
bool firstMouse = true;
int framebufferW = 1280, framebufferH = 720;
unsigned int cubeVAO = 0, cubeVBO = 0;

struct Instance { glm::vec3 position, scale, color; float rotationX = 0.0f; };
std::vector<Instance> scene;
std::vector<glm::vec3> capturePositions;

void saveScreenshot(const std::string& path){
    int w=framebufferW,h=framebufferH,row=((w*3+3)/4)*4;
    std::vector<unsigned char> rgb(size_t(w)*h*3),bmp(size_t(row)*h,0);
    glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){size_t s=(size_t(y)*w+x)*3,d=size_t(y)*row+x*3;bmp[d]=rgb[s+2];bmp[d+1]=rgb[s+1];bmp[d+2]=rgb[s];}
    unsigned int fileSize=54+unsigned(bmp.size());unsigned char header[54]{};header[0]='B';header[1]='M';
    header[2]=fileSize;header[3]=fileSize>>8;header[4]=fileSize>>16;header[5]=fileSize>>24;header[10]=54;header[14]=40;
    header[18]=w;header[19]=w>>8;header[20]=w>>16;header[21]=w>>24;header[22]=h;header[23]=h>>8;header[24]=h>>16;header[25]=h>>24;header[26]=1;header[28]=24;
    std::ofstream out(path,std::ios::binary);out.write((char*)header,54);out.write((char*)bmp.data(),std::streamsize(bmp.size()));
}

void framebufferCallback(GLFWwindow*, int w, int h) {
    framebufferW = std::max(1, w); framebufferH = std::max(1, h);
    glViewport(0, 0, framebufferW, framebufferH);
}
void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (firstMouse) { lastX = float(xpos); lastY = float(ypos); firstMouse = false; }
    float dx = float(xpos) - lastX, dy = lastY - float(ypos); lastX = float(xpos); lastY = float(ypos);
    camera.ProcessMouseMovement(dx, dy);
}
void scrollCallback(GLFWwindow*, double, double yoffset) { camera.ProcessMouseScroll(float(yoffset)); }

void generateMaze() {
    for (auto& row : maze) std::fill(std::begin(row), std::end(row), false);
    std::mt19937 rng(unsigned(std::chrono::high_resolution_clock::now().time_since_epoch().count()));
    std::vector<std::pair<int,int>> stack{{1,1}}; maze[1][1] = true;
    const std::array<std::pair<int,int>,4> dirs{{{2,0},{-2,0},{0,2},{0,-2}}};
    while (!stack.empty()) {
        auto [x,z] = stack.back(); std::vector<std::pair<int,int>> choices;
        for (auto [dx,dz] : dirs) { int nx=x+dx,nz=z+dz; if(nx>0&&nx<MAP_W-1&&nz>0&&nz<MAP_H-1&&!maze[nz][nx]) choices.push_back({dx,dz}); }
        if (choices.empty()) { stack.pop_back(); continue; }
        auto [dx,dz] = choices[rng()%choices.size()]; maze[z+dz/2][x+dx/2]=true; maze[z+dz][x+dx]=true; stack.push_back({x+dx,z+dz});
    }
    for(int i=0;i<18;++i){ int x=1+int(rng()%(MAP_W-2)),z=1+int(rng()%(MAP_H-2)); if(!maze[z][x]&&((maze[z][x-1]&&maze[z][x+1])||(maze[z-1][x]&&maze[z+1][x]))) maze[z][x]=true; }
    std::vector<glm::vec3> open;
    for(int z=1;z<MAP_H-1;++z)for(int x=1;x<MAP_W-1;++x)if(maze[z][x]){
        int degree=int(maze[z][x-1])+int(maze[z][x+1])+int(maze[z-1][x])+int(maze[z+1][x]);
        if(degree>=2)open.push_back({x*CELL,EYE_H,z*CELL});
    }
    capturePositions.clear();for(int i=0;i<6;++i)capturePositions.push_back(open[(i+1)*open.size()/7]);
    for(int z=2;z<MAP_H-2;++z) for(int x=2;x<MAP_W-2;++x) if(maze[z][x]&&maze[z-1][x]&&maze[z+1][x]){rampX=x;rampZ=z;return;}
}

bool walkable(float x,float z){
    // A walkable grid cell occupies the full CELL x CELL square.  Do not add a
    // margin at every cell edge: adjacent corridor cells must join seamlessly.
    // Player-radius samples provide the margin only where a corridor meets a wall.
    auto valid=[](float px,float pz){
        int gx=int(std::floor(px/CELL+0.5f)),gz=int(std::floor(pz/CELL+0.5f));
        return gx>=0&&gx<MAP_W&&gz>=0&&gz<MAP_H&&maze[gz][gx];
    };
    return valid(x-PLAYER_RADIUS,z-PLAYER_RADIUS)&&valid(x+PLAYER_RADIUS,z-PLAYER_RADIUS)&&valid(x-PLAYER_RADIUS,z+PLAYER_RADIUS)&&valid(x+PLAYER_RADIUS,z+PLAYER_RADIUS);
}
float floorHeight(float x,float z){ float cx=rampX*CELL,cz=rampZ*CELL; if(std::abs(x-cx)<CELL*.45f&&std::abs(z-cz)<CELL*.5f)return .22f*(z-cz)+.45f; return 0; }
void processInput(){
    if(glfwGetKey(window,GLFW_KEY_ESCAPE)==GLFW_PRESS)glfwSetWindowShouldClose(window,true);
    glm::vec3 old=camera.Position;
    float speed=glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS?5.0f:2.5f;
    // Movement is always based on the camera's current horizontal heading.
    // Looking up/down therefore cannot alter or reverse the W/S ground direction.
    glm::vec3 forward=glm::normalize(glm::vec3(camera.Front.x,0.0f,camera.Front.z));
    glm::vec3 right=glm::normalize(glm::cross(forward,glm::vec3(0,1,0)));
    glm::vec3 move(0.0f);
    if(glfwGetKey(window,GLFW_KEY_W)==GLFW_PRESS) move+=forward;
    if(glfwGetKey(window,GLFW_KEY_S)==GLFW_PRESS) move-=forward;
    if(glfwGetKey(window,GLFW_KEY_A)==GLFW_PRESS) move-=right;
    if(glfwGetKey(window,GLFW_KEY_D)==GLFW_PRESS) move+=right;
    if(glm::length(move)>0.001f) move=glm::normalize(move)*speed*deltaTime;
    glm::vec3 wanted=old+move;
    camera.Position=old;
    // Resolve X and Z independently so the player slides along a wall instead
    // of becoming stuck when approaching a corner diagonally.
    if(walkable(wanted.x,old.z)) camera.Position.x=wanted.x;
    if(walkable(camera.Position.x,wanted.z)) camera.Position.z=wanted.z;
    camera.Position.y=EYE_H+floorHeight(camera.Position.x,camera.Position.z);
}

float spawnYaw(){
    // Face the first open corridor instead of a boundary wall.
    if(startX+1<MAP_W&&maze[startZ][startX+1])return 0.0f;
    if(startZ+1<MAP_H&&maze[startZ+1][startX])return 90.0f;
    if(startX>0&&maze[startZ][startX-1])return 180.0f;
    return -90.0f;
}
float viewYawAt(const glm::vec3& p){
    int x=int(p.x/CELL+.5f),z=int(p.z/CELL+.5f);
    if(x+1<MAP_W&&maze[z][x+1])return 0;
    if(z+1<MAP_H&&maze[z+1][x])return 90;
    if(x>0&&maze[z][x-1])return 180;
    return -90;
}
void addInstance(glm::vec3 p,glm::vec3 s,glm::vec3 c,float rx=0){scene.push_back({p,s,c,rx});}
void buildScene(){
    scene.clear();
    for(int z=0;z<MAP_H;++z)for(int x=0;x<MAP_W;++x){ glm::vec3 p(x*CELL,0,z*CELL); if(maze[z][x]){
        if(x==rampX&&z==rampZ)addInstance(p+glm::vec3(0,.08f,0),{CELL,.16f,CELL*1.05f},{.40f,.35f,.18f},-6.3f); else addInstance(p+glm::vec3(0,-.1f,0),{CELL,.2f,CELL},{.36f,.32f,.16f});
        addInstance(p+glm::vec3(0,WALL_H+.1f,0),{CELL,.2f,CELL},{.24f,.23f,.17f});
    }else{ bool near=false; for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){int nx=x+dx,nz=z+dz;near|=nx>=0&&nx<MAP_W&&nz>=0&&nz<MAP_H&&maze[nz][nx];} if(near)addInstance(p+glm::vec3(0,WALL_H*.5f,0),{CELL,WALL_H,CELL},{.58f,.52f,.25f}); }}
    addInstance({startX*CELL,WALL_H-.18f,startZ*CELL},{1.6f,.08f,.34f},{1,.95f,.68f}); addInstance({(MAP_W-2)*CELL,WALL_H-.18f,(MAP_H-2)*CELL},{1.6f,.08f,.34f},{.62f,.78f,1});
}

void setupCube(){
    const float v[]={
    -.5,-.5,-.5,0,0,-1, .5,-.5,-.5,0,0,-1, .5,.5,-.5,0,0,-1, .5,.5,-.5,0,0,-1,-.5,.5,-.5,0,0,-1,-.5,-.5,-.5,0,0,-1,
    -.5,-.5,.5,0,0,1, .5,-.5,.5,0,0,1, .5,.5,.5,0,0,1, .5,.5,.5,0,0,1,-.5,.5,.5,0,0,1,-.5,-.5,.5,0,0,1,
    -.5,.5,.5,-1,0,0,-.5,.5,-.5,-1,0,0,-.5,-.5,-.5,-1,0,0,-.5,-.5,-.5,-1,0,0,-.5,-.5,.5,-1,0,0,-.5,.5,.5,-1,0,0,
    .5,.5,.5,1,0,0,.5,.5,-.5,1,0,0,.5,-.5,-.5,1,0,0,.5,-.5,-.5,1,0,0,.5,-.5,.5,1,0,0,.5,.5,.5,1,0,0,
    -.5,-.5,-.5,0,-1,0,.5,-.5,-.5,0,-1,0,.5,-.5,.5,0,-1,0,.5,-.5,.5,0,-1,0,-.5,-.5,.5,0,-1,0,-.5,-.5,-.5,0,-1,0,
    -.5,.5,-.5,0,1,0,.5,.5,-.5,0,1,0,.5,.5,.5,0,1,0,.5,.5,.5,0,1,0,-.5,.5,.5,0,1,0,-.5,.5,-.5,0,1,0};
    glGenVertexArrays(1,&cubeVAO);glGenBuffers(1,&cubeVBO);glBindVertexArray(cubeVAO);glBindBuffer(GL_ARRAY_BUFFER,cubeVBO);glBufferData(GL_ARRAY_BUFFER,sizeof(v),v,GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),nullptr);glEnableVertexAttribArray(0);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)(3*sizeof(float)));glEnableVertexAttribArray(1);
}
void drawScene(Shader& shader,const glm::mat4& view,const glm::mat4& projection,bool minimap){
    shader.use();shader.setMat4("view",view);shader.setMat4("projection",projection);shader.setVec3("viewPos",camera.Position);
    shader.setVec3("lightPos[0]",{startX*CELL,WALL_H-.35f,startZ*CELL});shader.setVec3("lightPos[1]",{(MAP_W-2)*CELL,WALL_H-.35f,(MAP_H-2)*CELL});
    shader.setVec3("lightColor[0]",{1,.86f,.55f});shader.setVec3("lightColor[1]",{.42f,.62f,1});shader.setBool("minimap",minimap);glBindVertexArray(cubeVAO);
    for(const auto&o:scene){glm::mat4 m(1);m=glm::translate(m,o.position);if(o.rotationX!=0)m=glm::rotate(m,glm::radians(o.rotationX),{1,0,0});m=glm::scale(m,o.scale);shader.setMat4("model",m);shader.setVec3("baseColor",o.color);glDrawArrays(GL_TRIANGLES,0,36);}
    if(minimap){glm::mat4 m(1);m=glm::translate(m,{camera.Position.x,WALL_H+.6f,camera.Position.z});m=glm::scale(m,{.65f,.25f,.65f});shader.setMat4("model",m);shader.setVec3("baseColor",{1,.12f,.08f});glDrawArrays(GL_TRIANGLES,0,36);}
}
}

int main(int argc,char** argv){
    bool captureMode=argc>1&&std::string(argv[1])=="--capture";
    if(!glfwInit()){std::cerr<<"GLFW initialization failed\n";return 1;}glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    window=glfwCreateWindow(framebufferW,framebufferH,"Backrooms Lab",nullptr,nullptr);if(!window){std::cerr<<"Window creation failed\n";glfwTerminate();return 1;}glfwMakeContextCurrent(window);glfwSwapInterval(1);
    if(!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)){std::cerr<<"GLAD failed\n";return 1;}glfwSetFramebufferSizeCallback(window,framebufferCallback);glfwSetCursorPosCallback(window,mouseCallback);glfwSetScrollCallback(window,scrollCallback);glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_DISABLED);glEnable(GL_DEPTH_TEST);glEnable(GL_CULL_FACE);
    generateMaze();buildScene();setupCube();camera=Camera({startX*CELL,EYE_H,startZ*CELL},{0,1,0},spawnYaw(),0);if(captureMode)camera=Camera(capturePositions[0],{0,1,0},viewYawAt(capturePositions[0]),0);Shader shader("shaders/backrooms.vert","shaders/backrooms.frag");double titleTimer=0;int frames=0;
    int captureIndex=0,captureDelay=0;
    while(!glfwWindowShouldClose(window)){float now=float(glfwGetTime());deltaTime=std::min(now-lastFrame,.05f);lastFrame=now;if(!captureMode)processInput();glViewport(0,0,framebufferW,framebufferH);glDisable(GL_SCISSOR_TEST);glClearColor(.070f,.064f,.042f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glm::mat4 proj=glm::perspective(glm::radians(camera.Zoom),float(framebufferW)/framebufferH,.08f,120.f);drawScene(shader,camera.GetViewMatrix(),proj,false);
        int mini=std::max(160,std::min(framebufferW,framebufferH)/3),mx=framebufferW-mini-18,my=framebufferH-mini-18;glEnable(GL_SCISSOR_TEST);glScissor(mx-3,my-3,mini+6,mini+6);glClearColor(.01f,.012f,.016f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glViewport(mx,my,mini,mini);glScissor(mx,my,mini,mini);
        glm::vec3 center((MAP_W-1)*CELL*.5f,0,(MAP_H-1)*CELL*.5f);glm::mat4 tv=glm::lookAt(center+glm::vec3(0,95,.01f),center,{0,0,-1});glm::mat4 tp=glm::ortho(-MAP_W*CELL*.52f,MAP_W*CELL*.52f,-MAP_H*CELL*.52f,MAP_H*CELL*.52f,1.f,150.f);glDisable(GL_CULL_FACE);drawScene(shader,tv,tp,true);glEnable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
        ++frames;if(now-titleTimer>=.5){float fps=frames/float(now-titleTimer);std::ostringstream ss;ss<<std::fixed<<std::setprecision(1)<<"Backrooms Lab | FPS "<<fps<<" | XYZ "<<camera.Position.x<<", "<<camera.Position.y<<", "<<camera.Position.z;glfwSetWindowTitle(window,ss.str().c_str());titleTimer=now;frames=0;}
        if(captureMode&&captureIndex<6&&++captureDelay>=3){std::ostringstream p;p<<"screenshots/scene_"<<(captureIndex+1)<<".bmp";saveScreenshot(p.str());++captureIndex;captureDelay=0;if(captureIndex<6){camera=Camera(capturePositions[captureIndex],{0,1,0},viewYawAt(capturePositions[captureIndex]),float((captureIndex%3-1)*3));}else glfwSetWindowShouldClose(window,true);}
        glfwSwapBuffers(window);glfwPollEvents();}
    glDeleteVertexArrays(1,&cubeVAO);glDeleteBuffers(1,&cubeVBO);glfwTerminate();return 0;
}
