#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

enum Camera_Movement { FORWARD, BACKWARD, LEFT, RIGHT };
class Camera {
public:
    glm::vec3 Position, Front{0,0,-1}, Up, Right, WorldUp;
    float Yaw, Pitch, MovementSpeed=2.5f, MouseSensitivity=.1f, Zoom=45.f;
    Camera(glm::vec3 position={0,0,0},glm::vec3 up={0,1,0},float yaw=-90,float pitch=0):Position(position),WorldUp(up),Yaw(yaw),Pitch(pitch){update();}
    glm::mat4 GetViewMatrix()const{return glm::lookAt(Position,Position+Front,Up);}
    void ProcessKeyboard(Camera_Movement d,float dt){float v=MovementSpeed*dt;if(d==FORWARD)Position+=Front*v;if(d==BACKWARD)Position-=Front*v;if(d==LEFT)Position-=Right*v;if(d==RIGHT)Position+=Right*v;}
    void ProcessMouseMovement(float x,float y,bool constrain=true){Yaw+=x*MouseSensitivity;Pitch+=y*MouseSensitivity;if(constrain)Pitch=glm::clamp(Pitch,-89.f,89.f);update();}
    void ProcessMouseScroll(float y){Zoom=glm::clamp(Zoom-y,1.f,45.f);}
private:
    void update(){glm::vec3 f;f.x=cos(glm::radians(Yaw))*cos(glm::radians(Pitch));f.y=sin(glm::radians(Pitch));f.z=sin(glm::radians(Yaw))*cos(glm::radians(Pitch));Front=glm::normalize(f);Right=glm::normalize(glm::cross(Front,WorldUp));Up=glm::normalize(glm::cross(Right,Front));}
};
