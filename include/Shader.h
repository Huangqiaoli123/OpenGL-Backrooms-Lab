#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

class Shader {
public:
    unsigned int ID=0;
    Shader(const char* vp,const char* fp){std::string vs=read(vp),fs=read(fp);unsigned int v=compile(GL_VERTEX_SHADER,vs,vp),f=compile(GL_FRAGMENT_SHADER,fs,fp);ID=glCreateProgram();glAttachShader(ID,v);glAttachShader(ID,f);glLinkProgram(ID);int ok;glGetProgramiv(ID,GL_LINK_STATUS,&ok);if(!ok){char log[2048];glGetProgramInfoLog(ID,2048,nullptr,log);std::cerr<<"Shader link error: "<<log<<'\n';}glDeleteShader(v);glDeleteShader(f);}
    ~Shader(){if(ID)glDeleteProgram(ID);}
    void use()const{glUseProgram(ID);}
    void setBool(const std::string& n,bool v)const{glUniform1i(glGetUniformLocation(ID,n.c_str()),int(v));}
    void setVec3(const std::string& n,const glm::vec3& v)const{glUniform3fv(glGetUniformLocation(ID,n.c_str()),1,&v[0]);}
    void setMat4(const std::string& n,const glm::mat4& v)const{glUniformMatrix4fv(glGetUniformLocation(ID,n.c_str()),1,GL_FALSE,&v[0][0]);}
private:
    static std::string read(const char* p){std::ifstream f(p);if(!f){std::cerr<<"Cannot read shader: "<<p<<'\n';return {};}std::ostringstream s;s<<f.rdbuf();return s.str();}
    static unsigned int compile(unsigned int type,const std::string& src,const char* name){unsigned int s=glCreateShader(type);const char* p=src.c_str();glShaderSource(s,1,&p,nullptr);glCompileShader(s);int ok;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[2048];glGetShaderInfoLog(s,2048,nullptr,log);std::cerr<<"Shader compile error ("<<name<<"): "<<log<<'\n';}return s;}
};
