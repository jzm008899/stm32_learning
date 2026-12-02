#include <bits/stdc++.h>
using namespace std;

#define 哈气 void
#define 大喵 (
#define 小喵 )
#define 大大喵 {
#define 小小喵 }
#define 喵 int
#define 喵入 cin
#define 喵出 cout
#define 喵嗷 '\n'
#define 喵返回 return
#define 喵如果 if
#define 喵否则 else
#define 喵一直 while
#define 喵等于 ==
#define 喵小于 <
#define 喵大等 >=
#define 喵自增 ++
#define 喵自减 --
#define 主喵 main

#define 猫猫哈气 喵出 << "哈气！！！" << 喵嗷
#define 老吴 喵出 << "老吴！！！" << 喵嗷
#define 你个你个你个 喵出 << "你个你个你个！！！" << 喵嗷

喵 主喵 大喵 哈气 小喵
大大喵
    喵 猫猫数量;
    喵 猫饼数量 = 0;

    喵出 << "欢迎来到猫猫斗兽场！" << 喵嗷;
    喵出 << "请输入猫猫数量：";
    喵入 >> 猫猫数量;

    喵如果 大喵 猫猫数量 喵小于 1 小喵
    大大喵
        喵出 << "猫猫数量不合法！" << 喵嗷;
        喵返回 0;
    小小喵

    喵如果 大喵 猫猫数量 喵等于 1 小喵
    大大喵
        猫猫哈气;
    小小喵
    喵否则
    大大喵
        喵一直 大喵 猫猫数量 喵大等 2 小喵
        大大喵
            老吴;

            猫猫数量 喵自减;
            猫饼数量 喵自增;

            你个你个你个;
        小小喵
    小小喵

    喵出 << "剩余猫猫：" << 猫猫数量 << 喵嗷;
    喵出 << "生产猫饼：" << 猫饼数量 << 喵嗷;
    喵出 << "猫猫斗兽场结束。" << 喵嗷;

    喵返回 0;
小小喵