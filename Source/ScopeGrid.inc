    // Cache the idle graphite pattern; only the points close to the pointer
    // need to be drawn on subsequent frames.
    static constexpr int gridX=69,gridY=231,gridWidth=1099,gridHeight=535,gridStep=21;
    static Image makeScopeGrid(){
        Image grid(Image::ARGB,gridWidth,gridHeight,true);
        Graphics g(grid);
        g.setColour(Colour(0xff716458).withAlpha(.36f));
        for(int y=7;y<gridHeight;y+=gridStep)
            for(int x=7;x<gridWidth;x+=gridStep)
                g.fillEllipse(float(x)-1.65f,float(y)-1.65f,3.3f,3.3f);
        return grid;
    }

    void drawScopeGrid(Graphics& g)const{
        if(scopeGrid.isValid())
            g.drawImage(scopeGrid,Rect(gridX,gridY,gridWidth,gridHeight));
        if(scopeForce<.006f)return;
        constexpr float radius=153.f;
        for(int y=gridY+7;y<gridY+gridHeight;y+=gridStep){
            if(std::abs(y-scopeCursor.y)>=radius)continue;
            for(int x=gridX+7;x<gridX+gridWidth;x+=gridStep){
                if(std::abs(x-scopeCursor.x)>=radius)continue;
                const float falloff=1.f-XY(float(x),float(y)).getDistanceFrom(scopeCursor)/radius;
                if(falloff<=0)continue;
                const float response=falloff*falloff*scopeForce;
                const float size=1.65f+4.4f*response;
                g.setColour(Colour(0xff827568).withAlpha(.56f*response));
                g.fillEllipse(float(x)-size,float(y)-size,size*2,size*2);
            }
        }
    }
