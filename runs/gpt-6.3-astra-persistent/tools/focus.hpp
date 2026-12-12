#pragma once
#include <vector>
// 半解析度、已套上鏡頭畸變的導引影像。鏡中虛像保留戶外的焦距。
struct Focus{
    int width,height;
    std::vector<float> cabin,water;
};
Focus guide(int w,int h,int frame);
