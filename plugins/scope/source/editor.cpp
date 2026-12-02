#include "processor.h"
#include "editor.h"

ScopeAudioProcessorEditor::ScopeAudioProcessorEditor(ScopeAudioProcessor& p, int paramcount, pluginpreset state, pluginparams params) : audio_processor(p), AudioProcessorEditor(&p), plugmachine_gui(*this, p, 0, 0, 1, 1, true, false) {

	knobcount = paramcount;
	for(int i = 0; i < paramcount; ++i) {
		knobs[i].id = params.pots[i].id;
		knobs[i].name = params.pots[i].name;
		knobs[i].value = params.pots[i].normalize(state.values[i]);
		knobs[i].isbool = params.pots[i].ttype == potentiometer::ptype::booltype;
		knobs[i].minimumvalue = params.pots[i].minimumvalue;
		knobs[i].maximumvalue = params.pots[i].maximumvalue;
		knobs[i].defaultvalue = params.pots[i].normalize(params.pots[i].defaultvalue);
		add_listener(knobs[i].id);
	}
	knobs[1].visible = knobs[0].value < .5f;
	knobs[2].visible = knobs[0].value > .5f;
	knobs[5].visible = knobs[0].value < .5f;
	knobs[3].svalue = (String)(round(knobs[3].value*400)*.1f)+"dB";

	float val = (pow(knobs[1].value,5)*240+.05f)/48000.f*400000;
	if(val < 10) val = round(val*100)/100.f;
	else if(val < 100) val = round(val*10)/10.f;
	else val = round(val);
	knobs[1].svalue = (String)val+"ms";
	      val = (pow(knobs[2].value,4)* 16+.05f)/48000.f*400000;
	if(val < 10) val = round(val*100)/100.f;
	else if(val < 100) val = round(val*10)/10.f;
	else val = round(val);
	knobs[2].svalue = (String)val+"ms";

	bgcol = Colour::fromHSV(knobs[7].value,knobs[8].value,1.f,1.f);
	ampdamp	.reset(knobs[3].value		,.08,-1,30);
	griddamp.reset(knobs[6].value		,.08,-1,30);
	rdamp	.reset(bgcol.getFloatRed()	,.15,-1,30);
	gdamp	.reset(bgcol.getFloatGreen(),.15,-1,30);
	bdamp	.reset(bgcol.getFloatBlue()	,.15,-1,30);
	vdamp	.reset(knobs[9].value		,.15,-1,30);

	calcvis();

	init();

	set_size(audio_processor.height.get()/.75f,audio_processor.height.get());
#ifdef BANNER
	banner_offset = 21.f/(height+21.f);
	getConstrainer()->setFixedAspectRatio(1.f/.75f-21.f/width);
#else
	getConstrainer()->setFixedAspectRatio(1.f/.75f);
#endif
	setResizable(true,false);
	setResizeLimits(200,150,20000,20000);

	knobcount = paramcount;
	for(int i = 0; i < knobcount; i++)
		add_listener(knobs[i].id);

	dontscale = false;
}
ScopeAudioProcessorEditor::~ScopeAudioProcessorEditor() {
	close();
}

void ScopeAudioProcessorEditor::resized() {
	if(dontscale) return;
	width = getWidth();
#ifdef BANNER
	height = getHeight()-21;
	banner_offset = 21.f/getHeight();
	float w = height/.75f;
	if(!isfullscreen)
		getConstrainer()->setFixedAspectRatio(1.f/.75f-21.f/w);
#else
	height = getHeight();
#endif
	if(!isfullscreen)
		audio_processor.height = height;
	debug_font.width = getWidth();
	debug_font.height = getHeight();
	debug_font.banner_offset = banner_offset;
	font.width = getWidth();
	font.height = getHeight();
	font.banner_offset = banner_offset;
	set_frame_buffer_size(&framebuffer,width,height);
}

void ScopeAudioProcessorEditor::newOpenGLContextCreated() {
	clearshader = add_shader(
//CLEAR VERT
R"(#version 150 core
in vec2 coords;
void main() {
	gl_Position = vec4(coords*2-1,0,1);
})",
//CLEAR FRAG
R"(#version 150 core
uniform float opacity;
out vec4 fragColor;
void main() {
	fragColor = vec4(0,0,0,opacity);
})");
	lineshader = add_shader(
//LINE VERT
R"(#version 150 core
in vec3 coords;
uniform float banner;
uniform vec2 bufferscale;
out float luminocity;
out float linex;
void main() {
	vec2 pos = (coords.xy*.5+.5)*bufferscale*2-1;
	gl_Position = vec4(vec2(pos.x,pos.y*(1-banner)-banner),0,1);
	luminocity = abs(coords.z);
	linex = coords.z>0?1:-1;
})",
//LINE FRAG
R"(#version 150 core
in float luminocity;
in float linex;
uniform float scaling;
uniform float opacity;
out vec4 fragColor;
void main() {
	fragColor = vec4(vec3(min(1,(1-abs(linex))*scaling*luminocity)),min(1,luminocity)*opacity);
})");
	baseshader = add_shader(
//BASE VERT
R"(#version 150 core
in vec2 coords;
uniform float banner;
uniform float ratio;
out vec2 uv;
out vec2 griduv;
void main() {
	gl_Position = vec4(vec2(coords.x,coords.y*(1-banner)+banner)*2-1,0,1);
	uv = coords;
	griduv = vec2(coords.x*ratio+(1-ratio)*.5,coords.y);
})",
//BASE FRAG
R"(#version 150 core
in vec2 uv;
in vec2 griduv;
uniform sampler2D basetex;
uniform sampler2D noisetex;
uniform sampler2D rendertex;
uniform sampler2D downscaletex;
uniform vec2 noiseoffset;
uniform vec2 res;
uniform vec3 bgcol;
uniform float val;
uniform float grid;
uniform float gweight[4] = float[](0.1964825501511404, 0.2969069646728344, 0.09447039785044732,0.010381362401148057);
out vec4 fragColor;
vec3 hueshift(vec3 color, float shift) {
	vec3 P = vec3(.55735)*dot(vec3(.55735),color);
	vec3 U = color-P;
	vec3 V = cross(vec3(.55735),U);
	color = U*cos(shift*6.2832)+V*sin(shift*6.2832)+P;
	return color;
}
void main() {
	float render = texture(   rendertex,uv).r*gweight[0];
	float bloom  = texture(downscaletex,uv).r*gweight[0];
	vec2 uvadd    = vec2(.25,.333)*)"+(String)(     LINEWIDTH*.7f)+R"(;
	vec2 bloomadd = vec2(.25,.333)*)"+(String)(BLOOMLINEWIDTH*.7f)+R"(;
	for(int i = 1; i < 4; i++) {
		render += texture(   rendertex,uv+i*   uvadd           ).r*gweight[i];
		render += texture(   rendertex,uv+i*   uvadd*vec2(-1,1)).r*gweight[i];
		render += texture(   rendertex,uv+i*   uvadd*vec2(1,-1)).r*gweight[i];
		render += texture(   rendertex,uv+i*   uvadd*       -1 ).r*gweight[i];
		bloom  += texture(downscaletex,uv+i*bloomadd           ).r*gweight[i];
		bloom  += texture(downscaletex,uv+i*bloomadd*vec2(-1,1)).r*gweight[i];
		bloom  += texture(downscaletex,uv+i*bloomadd*vec2(1,-1)).r*gweight[i];
		bloom  += texture(downscaletex,uv+i*bloomadd*       -1 ).r*gweight[i];
	}
	render = sin(render*1.5707963268);
	bloom = bloom*bloom*bloom*.3*(val+1);

	vec3 ui = vec3(texture(basetex,uv).rb,texture(basetex,max(min(griduv,1),0)).g).rbg;
	vec3 bgcolshift = hueshift(bgcol,((render+bloom)*ui.r+ui.b+ui.r-1)*-.05);
	fragColor = vec4((bgcolshift*val*(1-((1-ui.g)*grid))+pow(vec3(render*(1-((1-ui.g)*grid))+bloom),(3-bgcolshift*2)*(1-val)+val)-(1-texture(noisetex,uv*res+noiseoffset).rgb)*.09*(val*.75+.25))*ui.r+ui.b*val,1);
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
	add_texture(&basetex,BinaryData::base_webp,BinaryData::base_webpSize,GL_LINEAR,GL_LINEAR,GL_REPEAT,GL_REPEAT);
	add_texture(&noisetex,BinaryData::noise_webp,BinaryData::noise_webpSize,GL_NEAREST,GL_NEAREST,GL_REPEAT,GL_REPEAT);

	add_frame_buffer(&framebuffer,width,height);
	add_frame_buffer(&downscalebuffer,200/DOWNSCALEFACTOR,150/DOWNSCALEFACTOR,false,false);

	draw_init();
}
void ScopeAudioProcessorEditor::renderOpenGL() {
	draw_begin();

	//glEnable(GL_TEXTURE_2D);
	//glDisable(GL_LIGHTING);
	glEnable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_LINE_SMOOTH);
	glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
	context.extensions.glBindBuffer(GL_ARRAY_BUFFER,array_buffer);
	context.extensions.glBufferData(GL_ARRAY_BUFFER,sizeof(float)*8,square,GL_DYNAMIC_DRAW);
	framebuffer.makeCurrentRenderingTarget();

	// BG CLEAR
	clearshader->use();
	clearshader->setUniform("opacity",.7f);
	auto coord = context.extensions.glGetAttribLocation(clearshader->getProgramID(),"coords");
	context.extensions.glEnableVertexAttribArray(coord);
	context.extensions.glVertexAttribPointer(coord,2,GL_FLOAT,GL_FALSE,0,0);
	glDrawArrays(GL_TRIANGLE_STRIP,0,4);
	context.extensions.glDisableVertexAttribArray(coord);

	// LINE
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	lineshader->use();
	lineshader->setUniform("banner",banner_offset);
	lineshader->setUniform("scaling",(float)(width*dpi*LINEWIDTH*.15f));
	lineshader->setUniform("opacity",.2f);
	lineshader->setUniform("bufferscale",1.f,1.f);
	coord = context.extensions.glGetAttribLocation(lineshader->getProgramID(),"coords");
	context.extensions.glEnableVertexAttribArray(coord);
	context.extensions.glVertexAttribPointer(coord,3,GL_FLOAT,GL_FALSE,0,0);
	for(int i = 0; i < linechannelnum; ++i) {
		context.extensions.glBufferData(GL_ARRAY_BUFFER,sizeof(float)*linew*6,&line[i*4800],GL_DYNAMIC_DRAW);
		glDrawArrays(GL_TRIANGLE_STRIP,0,linew*2);
	}
	context.extensions.glDisableVertexAttribArray(coord);
	context.extensions.glBufferData(GL_ARRAY_BUFFER,sizeof(float)*8,square,GL_DYNAMIC_DRAW);
	glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

	framebuffer.releaseAsRenderingTarget();
	downscalebuffer.makeCurrentRenderingTarget();

	// BLOOM CLEAR
	clearshader->use();
	clearshader->setUniform("opacity",.3f);
	coord = context.extensions.glGetAttribLocation(clearshader->getProgramID(),"coords");
	context.extensions.glEnableVertexAttribArray(coord);
	context.extensions.glVertexAttribPointer(coord,2,GL_FLOAT,GL_FALSE,0,0);
	glDrawArrays(GL_TRIANGLE_STRIP,0,4);
	context.extensions.glDisableVertexAttribArray(coord);

	// BLOOM LINE
	lineshader->use();
	lineshader->setUniform("banner",banner_offset);
	lineshader->setUniform("scaling",1.f);
	lineshader->setUniform("opacity",.04f);
	lineshader->setUniform("bufferscale",(200/DOWNSCALEFACTOR)/((float)width*scaled_dpi),(150/DOWNSCALEFACTOR)/((float)height*scaled_dpi));
	coord = context.extensions.glGetAttribLocation(lineshader->getProgramID(),"coords");
	context.extensions.glEnableVertexAttribArray(coord);
	context.extensions.glVertexAttribPointer(coord,3,GL_FLOAT,GL_FALSE,0,0);
	for(int i = 0; i < linechannelnum; ++i) {
		context.extensions.glBufferData(GL_ARRAY_BUFFER,sizeof(float)*linew*6,&bloomline[i*4800],GL_DYNAMIC_DRAW);
		glDrawArrays(GL_TRIANGLE_STRIP,0,linew*2);
	}
	context.extensions.glDisableVertexAttribArray(coord);
	context.extensions.glBufferData(GL_ARRAY_BUFFER,sizeof(float)*8,square,GL_DYNAMIC_DRAW);

	downscalebuffer.releaseAsRenderingTarget();

	// BASE
	baseshader->use();
	coord = context.extensions.glGetAttribLocation(baseshader->getProgramID(),"coords");
	context.extensions.glEnableVertexAttribArray(coord);
	context.extensions.glVertexAttribPointer(coord,2,GL_FLOAT,GL_FALSE,0,0);
	context.extensions.glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D,framebuffer.getTextureID());
	baseshader->setUniform("rendertex",0);
	context.extensions.glActiveTexture(GL_TEXTURE1);
	basetex.bind();
	baseshader->setUniform("basetex",1);
	context.extensions.glActiveTexture(GL_TEXTURE2);
	noisetex.bind();
	baseshader->setUniform("noisetex",2);
	context.extensions.glActiveTexture(GL_TEXTURE2+1);
	glBindTexture(GL_TEXTURE_2D,downscalebuffer.getTextureID());
	baseshader->setUniform("downscaletex",3);
	baseshader->setUniform("banner",banner_offset);
	baseshader->setUniform("res",(width*dpi)/512.f,(height*dpi)/512.f);
	baseshader->setUniform("noiseoffset",random.nextFloat(),random.nextFloat());
	baseshader->setUniform("grid",(float)griddamp.nextvalue(knobs[6].value));
	baseshader->setUniform("bgcol",rdamp.nextvalue(bgcol.getFloatRed()),gdamp.nextvalue(bgcol.getFloatGreen()),bdamp.nextvalue(bgcol.getFloatBlue()));
	baseshader->setUniform("val",(float)vdamp.nextvalue(knobs[9].value));
	baseshader->setUniform("ratio",(width*.75f)/height);
	glDrawArrays(GL_TRIANGLE_STRIP,0,4);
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
			if(!knobs[i].visible) continue;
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
			if(!knobs[i].visible) continue;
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
void ScopeAudioProcessorEditor::openGLContextClosing() {
	draw_close();
}
void ScopeAudioProcessorEditor::calcvis() {
	if(!audio_processor.active.get()) return;
	audio_processor.active = false;

	// resize things
	if(audio_processor.channelnum <= 0) {
		channelnum = 0;
		linechannelnum = 0;
		return;
	}
	if(channelnum != audio_processor.channelnum) {
		channelnum = audio_processor.channelnum;
		linedata.resize(channelnum*800);
		for(int i = 0; i < (channelnum*800); ++i) linedata[i] = 0;
	}
	if(linechannelnum != (knobs[0].value<.5?channelnum:1)) {
		linechannelnum = knobs[0].value<.5?channelnum:1;
		line.resize(linechannelnum*4800);
		bloomline.resize(linechannelnum*4800);
	}

	// find sync point
	int syncindex = audio_processor.oscindex.get();
	float time = (knobs[0].value<.5?(pow(knobs[1].value,5)*240+.05f):(pow(knobs[2].value,4)*16+.05f))/48000.f*audio_processor.samplerate;
	int oscisize = audio_processor.oscisize;
	if(knobs[0].value < .5 && knobs[5].value > .5) {
		int maxindex = 0;
		int maxscore = -1;
		int startsync = syncindex-((audio_processor.samplerate/30)/fmax(1,floor(time)));
		int endsync = syncindex;

		for(int stage = 1; stage <= 2; ++stage) {
			if(stage == 2) {
				startsync = maxindex+(maxindex>startsync?-1:1);
				endsync = maxindex+(maxindex<(endsync-1)?2:0);
			}
			for(int syncpos = startsync; syncpos < endsync; syncpos += 2) {
				int score = 0;
				for(int sample = 0; sample < 800; ++sample) {
					int index = fmod(syncpos+sample-801+oscisize,oscisize);
					for(int channel = 0; channel < channelnum; ++channel)
						if((audio_processor.osci[channel*oscisize+index] > 0) == (linedata[channel*800+sample] > 0))
							++score;
				}
				if(score >= maxscore) {
					maxindex = syncpos;
					maxscore = score;
				}
			}
		}

		if(maxscore >= 0) syncindex = maxindex;
	}
	syncindex = fmod(syncindex-801+oscisize,oscisize);

	for(int sample = 0; sample < 800; ++sample) {
		int index = fmod(syncindex+sample,oscisize);
		for(int channel = 0; channel < channelnum; ++channel)
			linedata[channel*800+sample] = audio_processor.osci[channel*oscisize+index];
		linemode[sample] = audio_processor.oscimode[index];
	}

	// line calculous
	float pixel = 2.f/(linew-1);
	float amp = Decibels::decibelsToGain(ampdamp.nextvalue(knobs[3].value)*40);
	linew = (time<1?time:(fmod(time,1)+1))*400;
	float luminocity = 1;

	for(int c = 0; c < linechannelnum; ++c) {
		int readpos = 800-linew;
		float nextx = -1;
		float nexty = 0;
		if(knobs[0].value < .5) { // SCOPE
			nextx = -1;
			nexty = amp*linedata[readpos+c*800];
		} else { // PANORAMA
			nextx = amp*linedata[readpos]*.75f;
			nexty = amp*linedata[readpos+(channelnum>1?800:0)]*-1;
		}
		float x = nextx;
		float y = nexty;
		float prevx = nextx;
		float prevy = nexty;
		float angle1 = 0;
		float angle2 = 0;
		for(int i = 0; i < linew; ++i) {
			int readpos = i+1+(800-linew);
			prevx = x;
			prevy = y;
			x = nextx;
			y = nexty;
			if((i+1) < linew) {
				if(knobs[0].value < .5) { // SCOPE
					nextx = (i+1)*pixel-1;
					nexty = amp*linedata[readpos+c*800];
				} else { // PANORAMA
					nextx = amp*linedata[readpos]*.75f;
					nexty = amp*linedata[readpos+(channelnum>1?800:0)]*-1;
				}
			}
			if(knobs[0].value > .5) luminocity = 1-pow(1-((float)i)/linew,4);

			angle1 = std::atan2(y-prevy,x-prevx);
			if((i+1) < linew) angle2 = std::atan2(y-nexty,x-nextx);
			while((angle1-angle2) < -1.5707963268) angle1 += 3.1415926535*2;
			while((angle1-angle2) >  1.5707963268) angle1 -= 3.1415926535*2;
			float angle = (angle1+angle2)*.5;

			if(linemode[readpos-1]) {
				line[c*4800+i*6  ] = x;
				line[c*4800+i*6+3] = x;
				line[c*4800+i*6+1] = y+LINEWIDTH*.75f;
				line[c*4800+i*6+4] = -line[c*4800+i*6+1];
				line[c*4800+i*6+2] = luminocity+y/(LINEWIDTH*.75f);
				bloomline[c*4800+i*6+2] = line[c*4800+i*6+2]*.08f;
				bloomline[c*4800+i*6+5] = line[c*4800+i*6+5]*.08f;
			} else {
				line[c*4800+i*6  ] = x+cos(angle)*LINEWIDTH;
				line[c*4800+i*6+3] = x-cos(angle)*LINEWIDTH;
				line[c*4800+i*6+1] = y+sin(angle)*LINEWIDTH*.75f;
				line[c*4800+i*6+4] = y-sin(angle)*LINEWIDTH*.75f;
				line[c*4800+i*6+2] = luminocity;
				bloomline[c*4800+i*6+2] = line[c*4800+i*6+2];
				bloomline[c*4800+i*6+5] = line[c*4800+i*6+5];
			}
			line[c*4800+i*6+5] = -line[c*4800+i*6+2];

			bloomline[c*4800+i*6  ] = line[c*4800+i*6  ]+cos(angle)*BLOOMLINEWIDTH;
			bloomline[c*4800+i*6+3] = line[c*4800+i*6+3]-cos(angle)*BLOOMLINEWIDTH;
			bloomline[c*4800+i*6+1] = line[c*4800+i*6+1]+sin(angle)*BLOOMLINEWIDTH*.75f;
			bloomline[c*4800+i*6+4] = line[c*4800+i*6+4]-sin(angle)*BLOOMLINEWIDTH*.75f;
		}
	}
}
void ScopeAudioProcessorEditor::paint(Graphics& g) { }

void ScopeAudioProcessorEditor::timerCallback() {
	if(websiteht > -1) websiteht -= .0815;

	audio_processor.sleep = 0;
	calcvis();

	settingsopen = settingsopen*.8f+(audio_processor.settingsopen.get()?1:0)*.2f;

	update();
}

void ScopeAudioProcessorEditor::parameterChanged(const String& parameterID, float newValue) {
	for(int i = 0; i < knobcount; i++) if(knobs[i].id == parameterID) {
		knobs[i].value = knobs[i].normalize(newValue);
		if(parameterID == "xy") {
			knobs[1].visible = knobs[0].value < .5f;
			knobs[2].visible = knobs[0].value > .5f;
			knobs[5].visible = knobs[0].value < .5f;
		} else if(parameterID == "time" || parameterID == "timexy") {
			float val = (knobs[0].value<.5?(pow(knobs[1].value,5)*240+.05f):(pow(knobs[2].value,4)*16+.05f))/48000.f*400000;
			if(val < 10) val = round(val*100)/100.f;
			else if(val < 100) val = round(val*10)/10.f;
			else val = round(val);
			knobs[i].svalue = (String)val+"ms";
		} else if(parameterID == "scale") {
			knobs[3].svalue = (String)(round(knobs[3].value*400)*.1f)+"dB";
		} else if(parameterID == "hue" || parameterID == "saturation" || parameterID == "value") {
			bgcol = Colour::fromHSV(knobs[7].value,knobs[8].value,1.f,1.f);
		}
		return;
	}
}
void ScopeAudioProcessorEditor::mouseMove(const MouseEvent& event) {
	int prevhover = hover;
	hover = recalc_hover(event.x,event.y);
	if(hover == -2 && prevhover != -2 && websiteht <= -1) websiteht = .65f;
}
void ScopeAudioProcessorEditor::mouseExit(const MouseEvent& event) {
	hover = -1;
}
void ScopeAudioProcessorEditor::mouseDown(const MouseEvent& event) {
	if(dpi < 0) return;
	initialdrag = hover;
	if(hover > -1) {
		initialvalue = knobs[initialdrag].value;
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
void ScopeAudioProcessorEditor::mouseDrag(const MouseEvent& event) {
	if(initialdrag > -1) {
		if(knobs[initialdrag].isbool) {
			hover = recalc_hover(event.x,event.y);
			hover = initialdrag==hover?initialdrag:-1;
			if(knobs[initialdrag].value != (initialdrag==hover?(1-initialvalue):initialvalue))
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
void ScopeAudioProcessorEditor::mouseUp(const MouseEvent& event) {
	if(dpi < 0) return;
	if(initialdrag > -1) {
		audio_processor.apvts.getParameter(knobs[initialdrag].id)->endChangeGesture();
		if(hover > -1) {
			audio_processor.undo_manager.setCurrentTransactionName(
				(String)((knobs[initialdrag].value-initialvalue)>=0?"Increased ":"Decreased ") += knobs[initialdrag].name);
			audio_processor.undo_manager.beginNewTransaction();
		}
		if(!knobs[initialdrag].isbool) {
			event.source.enableUnboundedMouseMovement(false);
			Desktop::setMousePosition(dragpos);
		}
	} else if(initialdrag == -3 && hover == -3) {
		for(int i = 0; i < knobcount; i++) {
			knobs[i].defaultvalue = knobs[i].value;
			audio_processor.props.getUserSettings()->setValue(knobs[i].id,knobs[i].inflate(knobs[i].value));
			audio_processor.params.pots[i].defaultvalue = knobs[i].inflate(knobs[i].value);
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
void ScopeAudioProcessorEditor::mouseDoubleClick(const MouseEvent& event) {
	if(hover <= -1) return;
	if(knobs[hover].isbool) return;
	audio_processor.undo_manager.setCurrentTransactionName((String)"Reset " += knobs[hover].name);
	audio_processor.apvts.getParameter(knobs[hover].id)->setValueNotifyingHost(knobs[hover].defaultvalue);
	audio_processor.undo_manager.beginNewTransaction();
}
void ScopeAudioProcessorEditor::mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& wheel) {
	if(hover <= -1) return;
	if(knobs[hover].isbool) return;
	audio_processor.apvts.getParameter(knobs[hover].id)->setValueNotifyingHost(
		knobs[hover].value+wheel.deltaY*((event.mods.isShiftDown() || event.mods.isAltDown())?.03f:.2f));
}
int ScopeAudioProcessorEditor::recalc_hover(float x, float y) {
	if(x >= (SW+1)*settingsopen) return -1;
	int knoby = 0;
	for(int i = 0; i < knobcount; i++) {
		if(!knobs[i].visible) continue;
		if(y < ((knoby+1)*(font.line_height+PADDING*2+MARGIN*2)-MARGIN)) return i;
		++knoby;
	}
	if(y < ((knoby+1)*(font.line_height+PADDING*2+MARGIN*2)-MARGIN)) return -3;
	if(x >= (SW*.5-74) && x <= (SW*.5+73) && y >= (height-48) && y <= (height-4))
		return -2;
	return -1;
}