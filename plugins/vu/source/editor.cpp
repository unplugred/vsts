#include "processor.h"
#include "editor.h"

VUAudioProcessorEditor::VUAudioProcessorEditor(VUAudioProcessor& p, int paramcount, pluginpreset state, potentiometer pots[]) : audio_processor(p), AudioProcessorEditor(&p), plugmachine_gui(*this, p, 0, 0, 1.f, 1.f, true, false) {
	for(int i = 0; i < knobcount; i++) {
		knobs[i].id = pots[i].id;
		knobs[i].name = pots[i].name;
		knobs[i].value = state.values[i];
		knobs[i].isbool = pots[i].ttype == potentiometer::ptype::booltype;
		knobs[i].minimumvalue = pots[i].minimumvalue;
		knobs[i].maximumvalue = pots[i].maximumvalue;
		knobs[i].defaultvalue = pots[i].defaultvalue;
		add_listener(knobs[i].id);
	}
	knobs[0].svalue = String(knobs[0].value)+"dB";

	multiplier = 1.f/Decibels::decibelsToGain(knobs[0].value);
	stereodamp = knobs[3].value;

	init();

	set_size(round(audio_processor.height.get()*(32.f*(stereodamp+1)/19.f)),audio_processor.height.get());
#ifdef BANNER
	banner_offset = 21.f/getHeight();
	getConstrainer()->setFixedAspectRatio(32.f*(stereodamp+1)/19.f-21.f/width);
#else
	getConstrainer()->setFixedAspectRatio(32.f*(stereodamp+1)/19.f);
#endif
	setResizable(true,true);
	setResizeLimits(200,200,1920,1080);

	knobcount = paramcount;
	for(int i = 0; i < knobcount; i++)
		add_listener(knobs[i].id);

	dontscale = false;
}

VUAudioProcessorEditor::~VUAudioProcessorEditor() {
	close();
}

void VUAudioProcessorEditor::resized() {
	if(dontscale) return;
	width = getWidth();
#ifdef BANNER
	height = getHeight()-21;
	banner_offset = 21.f/getHeight();
	float w = height*(32.f*(stereodamp+1)/19.f);
	getConstrainer()->setFixedAspectRatio(32.f*(stereodamp+1)/19.f-21.f/w);
#else
	height = getHeight();
#endif
	audio_processor.height = height;
	debug_font.width = getWidth();
	debug_font.height = getHeight();
	debug_font.banner_offset = banner_offset;
	font.width = getWidth();
	font.height = getHeight();
	font.banner_offset = banner_offset;
}

void VUAudioProcessorEditor::newOpenGLContextCreated() {
	vushader = add_shader(
//VERT
R"(#version 150 core
in vec2 aPos;
uniform float rotation;
uniform float right;
uniform float stereo;
uniform float stereoinv;
uniform vec2 size;
uniform float banner;
out vec2 v_TexCoord;
out vec2 metercoords;
void main(){
	metercoords = aPos;
	if(stereo <= .001) {
		gl_Position = vec4((aPos*vec2(1,1-banner)+vec2(0,banner))*2-1,0,1);
		v_TexCoord = (aPos+vec2(2,0))*size;
	} else if(right < .5) {
		gl_Position = vec4((aPos*vec2(1,1-banner)+vec2(0,banner))*2-1,0,1);
		v_TexCoord = aPos*vec2(1+stereo,1)*size;
		metercoords.x = metercoords.x*(1+stereo)-.0387*stereo;
	} else {
		gl_Position = vec4((aPos.x+1)*(2-stereoinv)-1,(aPos.y*(1-banner)+banner)*2-1,0,1);
		v_TexCoord = (aPos+vec2(1,0))*size;
		metercoords.x+=.0465;
	}
	metercoords = (metercoords-.5)*vec2(32./19.,1)+vec2(0,.5);
	metercoords.y += stereoinv*.06+.04;
	metercoords = vec2(metercoords.x*cos(rotation)-metercoords.y*sin(rotation)+.5,metercoords.x*sin(rotation)+metercoords.y*cos(rotation));
	metercoords.y -= stereoinv*.06+.04;
})",
//FRAG
R"(#version 150 core
in vec2 v_TexCoord;
in vec2 metercoords;
uniform float peak;
uniform vec2 size;
uniform float stereo;
uniform float right;
uniform sampler2D vutex;
out vec4 fragColor;
void main(){

	if(peak >= .999) fragColor = texture(vutex,v_TexCoord+vec2(0,1-size.y*2));
	else {
		fragColor = texture(vutex,v_TexCoord+vec2(0,1-size.y));
		if(peak > .001) fragColor = fragColor*(1-peak)+texture(vutex,v_TexCoord+vec2(0,1-size.y*2))*peak;
	}
	vec4 mask = texture(vutex,v_TexCoord+vec2(0,1-size.y*3));
	vec4 ids = texture(vutex,v_TexCoord+vec2(0,1-size.y*4));
	if(right < .5 && stereo > .001 && stereo < .999) {
		vec3 single = texture(vutex,v_TexCoord+vec2(size.x*2,1-size.y)).rgb;
		if(peak >= .999) single = texture(vutex,v_TexCoord+vec2(size.x*2,1-size.y*2)).rgb;
		else single = single*(1-peak)+texture(vutex,v_TexCoord+vec2(size.x*2,1-size.y*2)).rgb*peak;
		fragColor = v_TexCoord.x>size.x?fragColor:(fragColor*stereo+vec4(single,1.)*(1-stereo));
		mask = mask*stereo+texture(vutex,v_TexCoord+vec2(size.x*2,1-size.y*3))*(1-stereo);
		ids = ids*stereo+texture(vutex,v_TexCoord+vec2(size.x*2,1-size.y*4))*(1-stereo);
	}

	vec3 meter = vec3(0.);
	if(metercoords.x > .001 && metercoords.y > .001 && metercoords.x < .999 && metercoords.y < .999)
		meter = texture(vutex,min(max(metercoords,0),1)*vec2(size.x*.59375,size.y)+vec2(size.x*3,1-size.y)).rgb*ids.b;
	vec3 shadow = vec3(1.);
	if(metercoords.x > .016 && metercoords.y > -.014 && metercoords.x < 1.14 && metercoords.y < .984)
		shadow = 1-texture(vutex,min(max(metercoords+vec2(-.015,.015),0),1)*vec2(size.x*.59375,size.y)+vec2(size.x*3,1-size.y*2)).rgb*ids.r*.15;
	fragColor = vec4(fragColor.rgb*(1-meter)*shadow+mask.rgb*meter,1.);
})");

	darkenshader = add_shader(
//DARKEN VERT
R"(#version 150 core
in vec2 coords;
uniform float width;
out float uv;
void main() {
	gl_Position = vec4(vec2(coords.x*width,coords.y)*2-1,0,1);
	uv = coords.x;
})",
//DARKEN FRAG
R"(#version 150 core
in float uv;
uniform float opacity;
out vec4 fragColor;
void main() {
	fragColor = vec4(0,0,0,(1-uv)*(1-uv)*opacity*opacity);
})");

	knobshader = add_shader(
//KNOB VERT
R"(#version 150 core
in vec2 coords;
uniform vec2 knobscale;
uniform vec2 knobpos;
uniform float banner;
out vec2 uv;
void main() {
	gl_Position = vec4(((coords*knobscale+knobpos)*vec2(1,1-banner)+vec2(0,banner))*2-1,0,1);
	uv = coords;
})",
//KNOB FRAG
R"(#version 150 core
in vec2 uv;
uniform float fill;
uniform float dpi;
uniform float ratio;
uniform float border;
out vec4 fragColor;
void main() {
	vec2 circ = uv;
	if(uv.x > .5) circ.x = 1-circ.x;
	circ = circ*vec2(ratio*2,2)-1;
	circ.x = min(circ.x,0);
	float x = max(0,min(1,.5+(1-sqrt(circ.x*circ.x+circ.y*circ.y))*dpi));
	x *= uv.x<fill?1:max(0,min(1,.5-(border-sqrt(circ.x*circ.x+circ.y*circ.y))*dpi));
	fragColor = vec4(1,1,1,x);
})");

	creditsshader = add_shader(
//CREDITS VERT
R"(#version 150 core
in vec2 coords;
uniform vec4 pos;
uniform float banner;
out vec2 uv;
out float xpos;
void main() {
	gl_Position = vec4(((coords*pos.zw+pos.xy)*vec2(1,1-banner)+vec2(0,banner))*2-1,0,1);
	uv = coords;
	xpos = coords.x;
})",
//CREDITS FRAG
R"(#version 150 core
in vec2 uv;
in float xpos;
uniform sampler2D creditstex;
uniform float shineprog;
out vec4 fragColor;
void main() {
	vec2 creditols = texture(creditstex,uv).rb;
	float shine = 0;
	if(xpos+shineprog < .65 && xpos+shineprog > 0)
		shine = texture(creditstex,uv+vec2(shineprog,0)).g;
	fragColor = vec4(1,1,1,(1-shine*.7)*creditols.r);
})");

	add_font(&font);

	add_texture(&creditstex, BinaryData::credits_webp, BinaryData::credits_webpSize, GL_NEAREST, GL_NEAREST);
	add_texture(&vutex, BinaryData::map_webp, BinaryData::map_webpSize);

	draw_init();
}
void VUAudioProcessorEditor::renderOpenGL() {
	draw_begin();

	//glEnable(GL_TEXTURE_2D);
	//glDisable(GL_LIGHTING);
	glEnable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	//glDisable(GL_ALPHA_TEST);
	glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

	context.extensions.glBindBuffer(GL_ARRAY_BUFFER, array_buffer);
	vushader->use();
	context.extensions.glActiveTexture(GL_TEXTURE0);
	vutex.bind();
	vushader->setUniform("vutex", 0);
	vushader->setUniform("banner", banner_offset);
	vushader->setUniform("rotation", (leftvu-.5f)*(1.47f-stereodamp*.025f));
	vushader->setUniform("peak", leftpeaklerp);
	vushader->setUniform("right", 0.f);
	vushader->setUniform("stereo", stereodamp);
	vushader->setUniform("stereoinv", 2-(1/(stereodamp*.5f+.5f)));
	vushader->setUniform("size", 800.f/vutex.getWidth(), 475.f/vutex.getHeight());
	context.extensions.glBufferData(GL_ARRAY_BUFFER, sizeof(float)*8, square, GL_DYNAMIC_DRAW);
	auto coord = context.extensions.glGetAttribLocation(vushader->getProgramID(),"aPos");
	context.extensions.glEnableVertexAttribArray(coord);
	context.extensions.glVertexAttribPointer(coord, 2, GL_FLOAT, GL_FALSE, 0, 0);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	if(stereodamp > .001) {
		vushader->setUniform("rotation", (rightvu-.5f)*1.445f);
		vushader->setUniform("peak", rightpeaklerp);
		vushader->setUniform("right", 1.f);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	}
	context.extensions.glDisableVertexAttribArray(coord);

	if(settingsopen > 0.0001f) {
		darkenshader->use();
		darkenshader->setUniform("width",((float)SW*1.5f)/width);
		darkenshader->setUniform("opacity",settingsopen*.9f);
		coord = context.extensions.glGetAttribLocation(creditsshader->getProgramID(),"coords");
		context.extensions.glEnableVertexAttribArray(coord);
		context.extensions.glVertexAttribPointer(coord,2,GL_FLOAT,GL_FALSE,0,0);
		glDrawArrays(GL_TRIANGLE_STRIP,0,4);
		context.extensions.glDisableVertexAttribArray(coord);

		knobshader->use();
		coord = context.extensions.glGetAttribLocation(knobshader->getProgramID(),"coords");
		context.extensions.glEnableVertexAttribArray(coord);
		context.extensions.glVertexAttribPointer(coord,2,GL_FLOAT,GL_FALSE,0,0);
		knobshader->setUniform("banner", banner_offset);
		knobshader->setUniform("border",1-2.f/((float)font.line_height+PADDING*2.f));
		knobshader->setUniform("dpi",dpi*((float)font.line_height+PADDING*2.f)*.5f);
		knobshader->setUniform("ratio",(SW-MARGIN*2.f)/((float)font.line_height+PADDING*2.f));
		knobshader->setUniform("knobscale",(SW-MARGIN*2.f)/width,((float)font.line_height+PADDING*2.f)/height);
		int knoby = 0;
		for(int i = 0; i < knobcount; i++) {
			knobshader->setUniform("knobpos",(float)round(MARGIN-(MARGIN+SW)*(1-settingsopen))/width,1-((knoby+1.f)*(font.line_height+PADDING*2+MARGIN*2)-MARGIN)/height);
			knobshader->setUniform("fill",(float)round(knobs[i].normalize(knobs[i].value)*SW)/SW);
			glDrawArrays(GL_TRIANGLE_STRIP,0,4);
			++knoby;
		}
		knobshader->setUniform("knobpos",(float)round(MARGIN-(MARGIN+SW)*(1-settingsopen))/width,1-((knoby+1.f)*(font.line_height+PADDING*2+MARGIN*2)-MARGIN)/height);
		knobshader->setUniform("fill",initialdrag==-3&&hover==-3?1.f:0.f);
		glDrawArrays(GL_TRIANGLE_STRIP,0,4);
		context.extensions.glDisableVertexAttribArray(coord);

		knoby = 0;
		font.shader->use();
		font.shader->setUniform("padding",((float)MARGIN)/width,((float)SW)/width);
		font.shader->setUniform("settingsopen",((float)round((MARGIN+SW)*(1-settingsopen)))/width);
		for(int i = 0; i < knobcount; i++) {
			font.shader->setUniform("fill",(float)round(knobs[i].normalize(knobs[i].value)*SW)/SW);
			font.shader->setUniform("hover",hover==i?1.f:0.f);
			String value = "";
			if(knobs[i].isbool) value = knobs[i].value>.5?"On":"Off";
			else if(knobs[i].svalue != "") value = knobs[i].svalue;
			else value = (String)(round(knobs[i].value*100)/100.f);
			font.draw_string(1,1,1,1,1,1,1,0," "+knobs[i].name+": "+value,0,((float)PADDING+MARGIN)/width,(knoby+.53f)*(font.line_height+PADDING*2+MARGIN*2)/height,0,.5f);
			++knoby;
		}
		font.shader->setUniform("fill",initialdrag==-3&&hover==-3?1.f:0.f);
		font.shader->setUniform("hover",hover==-3?1.f:0.f);
		font.draw_string(1,1,1,1,1,1,1,0,"Save as default",0,(SW*.5f+MARGIN)/width,(knoby+.53f)*(font.line_height+PADDING*2+MARGIN*2)/height,.5f,.5f);

		creditsshader->use();
		context.extensions.glActiveTexture(GL_TEXTURE0);
		creditstex.bind();
		creditsshader->setUniform("banner", banner_offset);
		creditsshader->setUniform("creditstex",0);
		creditsshader->setUniform("shineprog",websiteht);
		creditsshader->setUniform("pos",(SW*.5f-74.f-(MARGIN+SW)*(1-settingsopen))/width,2.f/height,148.f/width,46.f/height);
		coord = context.extensions.glGetAttribLocation(creditsshader->getProgramID(),"coords");
		context.extensions.glEnableVertexAttribArray(coord);
		context.extensions.glVertexAttribPointer(coord,2,GL_FLOAT,GL_FALSE,0,0);
		glDrawArrays(GL_TRIANGLE_STRIP,0,4);
		context.extensions.glDisableVertexAttribArray(coord);
	}

	draw_end();
}
void VUAudioProcessorEditor::openGLContextClosing() {
	draw_close();
}
void VUAudioProcessorEditor::paint(Graphics& g) {}

void VUAudioProcessorEditor::timerCallback() {
	if(websiteht > -1) websiteht -= .0815;

	int buffercount = audio_processor.buffercount.get();
	if(buffercount > 0) {
		leftrms = sqrt(audio_processor.leftvu.get()/buffercount);
		rightrms = sqrt(audio_processor.rightvu.get()/buffercount);
		audio_processor.leftvu = 0;
		audio_processor.rightvu = 0;
		audio_processor.buffercount = 0;

		if(audio_processor.leftpeak.get()) {
			leftpeak = true;
			audio_processor.leftpeak = false;
		}
		if(audio_processor.rightpeak.get()) {
			rightpeak = true;
			audio_processor.rightpeak = false;
		}

		bypassdetection = 0;
	} else if(bypassdetection > 5) {
		leftrms = 0;
		rightrms = 0;
		leftpeak = false;
		rightpeak = false;
	} else bypassdetection++;

	leftvu = functions::smoothdamp(leftvu,fmin(leftrms*multiplier,1),&leftvelocity,knobs[(leftrms*multiplier)>leftvu?1:2].value*.05f,-1,.03333f);
	if(knobs[3].value>.5) rightvu = functions::smoothdamp(rightvu,fmin(rightrms*multiplier,1),&rightvelocity,knobs[(rightrms*multiplier)>rightvu?1:2].value*.05f,-1,.03333f);
	leftpeaklerp = functions::smoothdamp(leftpeaklerp,leftpeak?1:0,&leftpeakvelocity,0.027f,-1,.03333f);
	rightpeaklerp = functions::smoothdamp(rightpeaklerp,rightpeak?1:0,&leftpeakvelocity,0.027f,-1,.03333f);

	if(leftpeaklerp >= .999 && ++lefthold >= 2) {
		leftpeak = false;
		lefthold = 0;
	}
	if(rightpeaklerp >= .999 && ++righthold >= 2) {
		rightpeak = false;
		righthold = 0;
	}

	float prevstereodamp = stereodamp;
	stereodamp = functions::smoothdamp(stereodamp,knobs[3].value,&stereovelocity,0.3,-1,.03333f);
	if(prevstereodamp > .0001 && prevstereodamp < .9999) {
		int h = audio_processor.height.get();
		float w = h*32.f*(stereodamp+1)/19.f;
#ifdef BANNER
		getConstrainer()->setFixedAspectRatio(32.f*(stereodamp+1)/19.f-21.f/w);
#else
		getConstrainer()->setFixedAspectRatio(32.f*(stereodamp+1)/19.f);
#endif
		set_size(round(w),h);
	}

	settingsopen = settingsopen*.8f+(audio_processor.settingsopen.get()?1:0)*.2f;

	update();
}

void VUAudioProcessorEditor::parameterChanged(const String& parameterID, float newValue) {
	for(int i = 0; i < knobcount; i++) if(knobs[i].id == parameterID) {
		if(i == 0) {
			multiplier = 1.f/Decibels::decibelsToGain((float)newValue);
			knobs[i].svalue = String(newValue)+"dB";
		}
		knobs[i].value = newValue;
		return;
	}
}
void VUAudioProcessorEditor::mouseMove(const MouseEvent& event) {
	int prevhover = hover;
	hover = recalc_hover(event.x,event.y);
	if(hover == -2 && prevhover != -2 && websiteht <= -1) websiteht = .65f;
}
void VUAudioProcessorEditor::mouseExit(const MouseEvent& event) {
	hover = -1;
}
void VUAudioProcessorEditor::mouseDown(const MouseEvent& event) {
	if(dpi < 0) return;
	initialdrag = hover;
	if(hover > -1) {
		initialvalue = knobs[initialdrag].normalize(knobs[initialdrag].value);
		valueoffset = 0;
		audio_processor.undo_manager.beginNewTransaction();
		audio_processor.apvts.getParameter(knobs[initialdrag].id)->beginChangeGesture();
		if(knobs[initialdrag].isbool) {
			audio_processor.apvts.getParameter(knobs[initialdrag].id)->setValueNotifyingHost(1-initialvalue);
		} else {
			dragpos = event.getScreenPosition();
			event.source.enableUnboundedMouseMovement(true);
		}
	} else if(hover == -1) {
		audio_processor.settingsopen = !audio_processor.settingsopen.get();
	}
}
void VUAudioProcessorEditor::mouseDrag(const MouseEvent& event) {
	if(initialdrag > -1) {
		if(knobs[initialdrag].isbool) {
			hover = recalc_hover(event.x,event.y);
			hover = initialdrag==hover?initialdrag:-1;
			if(knobs[initialdrag].normalize(knobs[initialdrag].value) != (initialdrag==hover?(1-initialvalue):initialvalue))
				audio_processor.apvts.getParameter(knobs[initialdrag].id)->setValueNotifyingHost(initialdrag==hover?(1-initialvalue):initialvalue);
		} else {
			if(!finemode && (event.mods.isShiftDown() || event.mods.isAltDown())) {
				finemode = true;
				initialvalue -= (event.getDistanceFromDragStartY()-event.getDistanceFromDragStartX())*.0045f;
			} else if(finemode && !(event.mods.isShiftDown() || event.mods.isAltDown())) {
				finemode = false;
				initialvalue += (event.getDistanceFromDragStartY()-event.getDistanceFromDragStartX())*.0045f;
			}

			float value = initialvalue-(event.getDistanceFromDragStartY()-event.getDistanceFromDragStartX())*(finemode?.0005f:.005f);
			audio_processor.apvts.getParameter(knobs[initialdrag].id)->setValueNotifyingHost(value-valueoffset);

			valueoffset = fmax(fmin(valueoffset,value+.1f),value-1.1f);
		}
	} else if(initialdrag == -2) {
		int prevhover = hover;
		hover = recalc_hover(event.x,event.y)==-2?-2:-1;
		if(hover == -2 && prevhover != -2 && websiteht < -1) websiteht = .65f;
	} else if(initialdrag == -3) {
		hover = recalc_hover(event.x,event.y);
		hover = initialdrag==hover?initialdrag:-1;
	}
}
void VUAudioProcessorEditor::mouseUp(const MouseEvent& event) {
	if(dpi < 0) return;
	if(initialdrag > -1) {
		audio_processor.apvts.getParameter(knobs[initialdrag].id)->endChangeGesture();
		if(hover > -1) {
			audio_processor.undo_manager.setCurrentTransactionName(
				(String)((knobs[initialdrag].normalize(knobs[initialdrag].value)-initialvalue)>=0?"Increased ":"Decreased ") += knobs[initialdrag].name);
			audio_processor.undo_manager.beginNewTransaction();
		}
		if(!knobs[initialdrag].isbool) {
			event.source.enableUnboundedMouseMovement(false);
			Desktop::setMousePosition(dragpos);
		}
	} else if(initialdrag == -3 && hover == -3) {
		for(int i = 0; i < knobcount; i++) {
			knobs[i].defaultvalue = knobs[i].value;
			audio_processor.props.getUserSettings()->setValue(knobs[i].id,knobs[i].value);
			audio_processor.pots[i].defaultvalue = knobs[i].value;
		}
	} else {
		hover = recalc_hover(event.x,event.y);
		if(hover == -2) {
			if(initialdrag == -2) URL("https://vst.unplug.red/").launchInDefaultBrowser();
			else if(websiteht < -1) websiteht = .65f;
		}
	}
	initialdrag = -1;
}
void VUAudioProcessorEditor::mouseDoubleClick(const MouseEvent& event) {
	if(hover <= -1) return;
	if(knobs[hover].isbool) return;
	audio_processor.undo_manager.setCurrentTransactionName((String)"Reset " += knobs[hover].name);
	audio_processor.apvts.getParameter(knobs[hover].id)->setValueNotifyingHost(knobs[hover].normalize(knobs[hover].defaultvalue));
	audio_processor.undo_manager.beginNewTransaction();
}
void VUAudioProcessorEditor::mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& wheel) {
	if(hover <= -1 || knobs[hover].isbool) return;
	audio_processor.apvts.getParameter(knobs[hover].id)->setValueNotifyingHost(
		knobs[hover].normalize(knobs[hover].value)+(wheel.deltaY>0?1.f:-1.f)*fmax(1.f/(knobs[hover].maximumvalue-knobs[hover].minimumvalue),fabs(wheel.deltaY)*((event.mods.isShiftDown() || event.mods.isAltDown())?.03f:.2f)));
}
int VUAudioProcessorEditor::recalc_hover(float x, float y) {
	if(x >= (SW+1)*settingsopen) return -1;
	int knoby = 0;
	for(int i = 0; i < knobcount; i++) {
		if(y < ((knoby+1)*(font.line_height+PADDING*2+MARGIN*2)-MARGIN)) return i;
		++knoby;
	}
	if(y < ((knoby+1)*(font.line_height+PADDING*2+MARGIN*2)-MARGIN)) return -3;
	if(x >= (SW*.5-74) && x <= (SW*.5+73) && y >= (height-48) && y <= (height-4))
		return -2;
	return -1;
}
