// Small line icons for the launcher tabs and settings groups. Draw them
// at the same scale as the labels without depending on a symbol font.
static void fusion_icon(const char *name, ImVec2 origin, float size, ImU32 col) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float s = size / 24, pen = s * 1.9f;
    auto p = [&](float x, float y) { return ImVec2(origin.x + s*x, origin.y + s*y); };
    auto line = [&](float x, float y, float u, float v) { dl->AddLine(p(x,y), p(u,v), col, pen); };
    auto is = [&](const char *t) { return strcmp(name,t) == 0; };
    if (is("SCREEN") || is("DISPLAY") || is("THIS PC")) {
        dl->AddRect(p(2,3), p(22,17), col, 2*s, 0, pen);
        line(12,17,12,21); line(7,21,17,21);
    } else if (is("MOTION") || is("PERFORMANCE") || is("OVERLAY")) {
        dl->PathArcTo(p(12,14), 9*s, 2.6f, 6.825f, 24); dl->PathStroke(col, 0, pen);
        line(12,15,17,9); dl->AddCircleFilled(p(12,15), 2*s, col);
    } else if (is("GAME") || is("HOW TO PLAY")) {
        dl->AddTriangleFilled(p(6,3),p(21,12),p(6,21),col);
    } else if (is("COLOUR")) {
        for (int i=0; i<3; i++) dl->AddCircle(p(i==0?12:i==1?8:16,i==0?8:15), 5.5f*s, col, 24, pen);
    } else if (is("GAME FILES") || is("FOLDERS")) {
        line(2,6,9,6); line(9,6,12,9); line(12,9,22,9); line(22,9,22,20); line(22,20,2,20); line(2,20,2,6);
    } else if (is("CONTROLS") || is("CONTROLLER") || is("YOUR CONTROLLER") || is("DRIVING")) {
        dl->AddRect(p(1,5),p(23,19),col,5*s,0,pen);
        line(5,12,11,12); line(8,9,8,15);
        dl->AddCircleFilled(p(16,13),1.4f*s,col); dl->AddCircleFilled(p(19,10),1.4f*s,col);
    } else if (is("GRAPHICS") || is("RENDERING") || is("SHADERS")) {
        line(1,8,12,3); line(12,3,23,8); line(23,8,12,13); line(12,13,1,8);
        line(2,13,12,18); line(12,18,22,13); line(2,17,12,22); line(12,22,22,17);
    } else if (is("EFFECTS")) {
        for (int i=0; i<8; i++) { float a = i*0.785398f, x = cosf(a), y = sinf(a); line(12+7*x,12+7*y,12+11*x,12+11*y); }
        dl->AddCircle(p(12,12),4*s,col,20,pen);
    } else {
        for (int i=0; i<3; i++) {
            int x = i==1 ? 16 : 8, y = 5+7*i;
            line(2,y,x-2,y); line(x+2,y,22,y); dl->AddCircle(p(x,y),2*s,col,12,pen);
        }
    }
}
