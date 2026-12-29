// Pruebas de src/sugerencias.cpp en el PC: sh tests/run.sh
#include "sugerencias.h"
#include <cstdio>
#include <cstring>
#include <memory>
using namespace yv; using V=std::vector<std::string>;
static int mal=0,n=0;
#define OK(c) do{n++; if(!(c)){mal++; printf("FALLA l.%d: %s\n",__LINE__,#c);} }while(0)
static bool lee(const std::string&s,V&v){ // en memoria exacta, para que ASan vea lecturas de más
  return lee_sugerencias(s,v);}
static bool igual(const std::vector<Sugerencia>&a,std::initializer_list<std::pair<const char*,bool>> b){
  if(a.size()!=b.size())return false;
  size_t i=0; for(auto&x:b){ if(a[i].texto!=x.first||a[i].reciente!=x.second)return false; i++;} return true;}
int main(){
  OK(pliega("CANÇÃO você")=="cancao voce");
  { V r; OK(lee(R"(["ps v",["ps vita","ps vr2"],[],{"google:suggestsubtypes":[[512,433],[512]]}])",r)&&r.size()==2); }  // forma real de YouTube
  OK(pliega("  ÁÉÍÓÚÜ  áéíóúü ")=="aeiouu aeiouu"); OK(pliega("AÑO ñandú")=="año ñandu"); OK(pliega("日本 😀 É")=="日本 😀 e");
  OK(pliega("")==""); OK(pliega(" \t\n ")==""); OK(pliega("a\t\n b")=="a b"); OK(pliega("Ç è")=="c è");
  OK(pliega("\xC3")=="\xC3"); OK(pliega("a\xF0\x9F")=="a\xF0\x9F");
  V v{"viejo"};
  OK(lee(R"(["ps v",["ps vita","ps vr"],[],{"a":[1,2,{"b":null}]}])",v)&&v==(V{"ps vita","ps vr"}));
  OK(lee(R"(["x",[]])",v)&&v.empty());
  OK(lee(" [ \"x\" , [ \"a\" , \"b\" ] ] \n",v)&&v.size()==2);
  OK(lee(R"(["x",["\u00f1and\u00FA","\ud83d\ude00","a\"b\\c\/d\n\t\b\f\r"]])",v)&&v==(V{"ñandú","😀","a\"b\\c/d\n\t\b\f\r"}));
  OK(lee(R"(["x",["\ud83d","\ude00","\ud83dz","\ud83d\u0041","\ud83d\ud83d\ude00"]])",v)&&v==(V{"\uFFFD","\uFFFD","\uFFFDz","\uFFFD""A","\uFFFD😀"}));
  OK(lee(R"(["x",["a]b","c,[d"]])",v)&&v==(V{"a]b","c,[d"}));
  const std::string bueno=R"(["pñ\u00f1",["uno\ud83d\ude00","dos\\"],[],{"k":"v]"}])"; OK(lee(bueno,v));
  bool corte=true; for(size_t i=0;i<bueno.size();i++){ V w{"x"}; if(lee(bueno.substr(0,i),w)||!w.empty()){corte=false; printf("  corte %zu aceptado o con salida\n",i);} } OK(corte);
  for(const char*m:{"","null","{}","[]","[1]","[\"x\"]","[\"x\",1]","[\"x\",[1]]","[\"x\",[\"a\",]]","[\"x\",[\"a\" \"b\"]]","[\"x\",[\"\\q\"]]","[\"x\",[\"\\u12G4\"]]","[1,[\"a\"]]","[\"x\",[\"a\"]] basura","<html>"}){
    v={"x"}; bool r=lee(m,v); n++; if(r||!v.empty()){mal++; printf("FALLA acepta o deja salida: %s\n",m);} }
  std::string hondo="[\"x\",[],"+std::string(200000,'['); v={"x"}; OK(!lee(hondo,v));
  OK(igual(mezcla("ps",{"PS Vita","linux","ps5","Psp","ps1"},{"ps vita","ps plus","PS5"},10),{{"PS Vita",1},{"ps5",1},{"Psp",1},{"ps plus",0}}));
  OK(igual(mezcla("musica",{"Música","música lofi"},{"musica","MÚSICA  LOFI","musica 80","","  "},10),{{"música lofi",1},{"musica 80",0}}));
  OK(igual(mezcla("",{"a","b","c","d","A",""},{"z"},10),{{"a",1},{"b",1},{"c",1},{"d",1}}));
  OK(igual(mezcla("  ",{"a","b"},{"z"},10),{{"a",1},{"b",1}}));
  OK(mezcla("p",{"p1"},{"p2","p3"},2).size()==2); OK(mezcla("p",{"p1"},{"p2"},0).empty());
  OK(igual(mezcla("p",{"p1","P1","p2","p3","p4"},{},10),{{"p1",1},{"p2",1},{"p3",1}}));
  OK(igual(mezcla("año",{"ano nuevo","año nuevo"},{},9),{{"año nuevo",1}}));
  printf("%d comprobaciones, %d fallos\n",n,mal); return mal!=0;}
