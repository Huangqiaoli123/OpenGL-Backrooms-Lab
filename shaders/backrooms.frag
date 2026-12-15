#version 330 core
out vec4 FragColor;
in vec3 FragPos;
in vec3 Normal;
uniform vec3 baseColor;
uniform vec3 viewPos;
uniform vec3 lightPos[2];
uniform vec3 lightColor[2];
uniform bool minimap;
float hash21(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
void main(){
 vec3 n=normalize(Normal);float grid=smoothstep(.46,.49,max(abs(fract(FragPos.x*.5)-.5),abs(fract(FragPos.z*.5)-.5)));float stains=hash21(floor(FragPos.xz*1.7))*.06;vec3 material=baseColor*(.90+grid*.12-stains);vec3 color=material*.32;
 for(int i=0;i<2;++i){vec3 dvec=lightPos[i]-FragPos;float d=length(dvec);float diff=max(dot(n,normalize(dvec)),0.0);float atten=1.0/(1.0+.025*d+.0045*d*d);color+=material*lightColor[i]*(.24+diff)*atten*6.5;}
 color*=.97+.03*sin(FragPos.x*2.1+FragPos.z*1.7);if(minimap){FragColor=vec4(baseColor*1.25,1);return;}float d=length(viewPos-FragPos);float fog=1.0-exp(-.020*.020*d*d);FragColor=vec4(mix(color,vec3(.115,.105,.070),clamp(fog,0.0,.82)),1);
}
