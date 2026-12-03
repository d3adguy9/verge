    static constexpr float padX=620,padY=492,padRadius=187;
    static XY listener(){return {padX,padY};}
    static bool inPad(XY q){return (q-listener()).getDistanceFromOrigin()<=padRadius+16;}

    void setPoint(XY q){
        const auto offset=q-listener();
        const float distance=offset.getDistanceFromOrigin();
        const float scale=distance<9.f?0.f:100.f/jmax(padRadius,distance);
        set(PositionX,offset.x*scale);
        set(PositionY,-offset.y*scale);
        repaint();
    }

    void drawPosition(Graphics& g){
        const bool on=p.value(PositionOn)>.5f;
        const auto head=listener();
        const XY offset(p.value(PositionX)*.01f,-p.value(PositionY)*.01f);
        const float distance=offset.getDistanceFromOrigin();
        const auto source=head+offset*(padRadius/jmax(1.f,distance));

        g.setGradientFill(ColourGradient(Colour(0xff302820),padX,padY,Colour(0xff211e1a),padX,padY+padRadius,true));
        g.fillEllipse(padX-padRadius,padY-padRadius,padRadius*2,padRadius*2);
        g.setColour(Colour(0xff51443a));
        for(float fraction:{.33f,.66f,1.f}){
            float r=padRadius*fraction;
            g.drawEllipse(padX-r,padY-r,r*2,r*2,fraction==1.f?2.f:1.f);
        }
        for(int i=0;i<8;++i){
            float angle=i*MathConstants<float>::pi/4;
            const XY unit(std::sin(angle),-std::cos(angle));
            g.drawLine(Line<float>(head+unit*31,head+unit*padRadius),1.f);
        }
        const auto caption=Colour(0xffa99b89);
        label(g,"FRONT",Rect(padX-90,padY-padRadius-43,180,33),22,caption);
        label(g,"BACK",Rect(padX-90,padY+padRadius+8,180,30),22,caption);
        label(g,"LEFT",Rect(padX-padRadius-116,padY-16,100,32),22,caption);
        label(g,"RIGHT",Rect(padX+padRadius+16,padY-16,100,32),22,caption);

        // The small marker at the centre looks toward the front of the pad.
        g.setColour(Colour(0xff8a7966));
        g.drawEllipse(padX-18,padY-19,36,38,2.f);
        Path facing;facing.addTriangle(padX,padY-34,padX-5,padY-25,padX+5,padY-25);g.fillPath(facing);
        if(distance>.01f){
            g.setColour(Colour(on?0xffa96033:0xff64554a));
            g.drawLine(Line<float>(head,source),1.5f);
        }
        g.setColour(Colour(on?0xffdd671f:0xff8f6c52).withAlpha(.22f));
        g.fillEllipse(source.x-19,source.y-19,38,38);
        g.setColour(Colour(on?0xffffa258:0xffbc9c80));
        g.fillEllipse(source.x-10,source.y-10,20,20);
        g.setColour(Colour(on?0xffffd6a5:0xffe6c6a9));
        g.fillEllipse(source.x-3,source.y-3,6,6);

        String direction="CENTER";
        if(distance>.01f){
            float degrees=std::atan2(offset.x,-offset.y)*180/MathConstants<float>::pi;
            const char* names[]={"FRONT","FRONT RIGHT","RIGHT","BACK RIGHT","BACK","BACK LEFT","LEFT","FRONT LEFT"};
            const int sector=(roundToInt(degrees/45)+8)%8;
            direction=String(names[sector])+"   /   "+String(roundToInt(jmin(1.f,distance)*100))+"%";
        }
        label(g,direction,Rect(padX-224,734,448,27),20,on?Colour(0xffffb576):caption);
    }
