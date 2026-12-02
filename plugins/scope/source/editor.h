#pragma once
#include "includes.h"
#include "functions.h"
#include "processor.h"
using namespace gl;

#define LINEWIDTH 0.01
#define BLOOMLINEWIDTH 0.15
#define DOWNSCALEFACTOR 5

#define SW 200
#define PADDING 2
#define MARGIN 2

class settingsfont : public cool_font {
public:
	settingsfont() {
		image = ImageCache::getFromMemory(BinaryData::input_webp, BinaryData::input_webpSize);
		texture_width = 290;
		texture_height = 512;
		line_height = 16;
		vert =
R"(#version 150 core
in vec2 aPos;
uniform vec4 pos;
uniform vec4 texpos;
uniform vec2 padding;
uniform float settingsopen;
out vec2 uv;
out float filluv;
void main(){
	gl_Position = vec4((aPos*pos.zw+pos.xy-vec2(settingsopen,0))*2-1,0,1);
	gl_Position.y *= -1;
	uv = (aPos*texpos.zw+texpos.xy);
	uv.y = 1-uv.y;
	filluv = (aPos.x*pos.z+pos.x)/padding.y-padding.x+settingsopen;
})";
		frag =
R"(#version 150 core
in vec2 uv;
in float filluv;
uniform sampler2D tex;
uniform vec2 res;
uniform float dpi;
uniform float fill;
uniform float hover;
out vec4 fragColor;
void main(){
	vec2 nuv = uv;
	if(dpi > 1) {
		nuv *= res;
		if(mod(nuv.x,1)>.5) nuv.x = floor(nuv.x)+(1-min((1-mod(nuv.x,1))*dpi*2,.5));
		else nuv.x = floor(nuv.x)+min(mod(nuv.x,1)*dpi*2,.5);
		if(mod(nuv.y,1)>.5) nuv.y = floor(nuv.y)+(1-min((1-mod(nuv.y,1))*dpi*2,.5));
		else nuv.y = floor(nuv.y)+min(mod(nuv.y,1)*dpi*2,.5);
		nuv /= res;
	}
	float text = 0;
	if(hover > .5) {
		text  = texture(tex,nuv+vec2(1/res.x,0)).r;
		text += texture(tex,nuv-vec2(1/res.x,0)).r;
	} else {
		text = texture(tex,nuv).r;
	}
	fragColor = vec4(filluv<fill?vec3(0,0,0):vec3(1),text);
})";
		mono = true;
		mono_width = 9;
		mono_height = 16;
		is_scaled = true;
	};
};
struct knob {
	float value = .5f;
	String id;
	String name;
	String svalue = "";
	float minimumvalue = 0.f;
	float maximumvalue = 1.f;
	float defaultvalue = 0.f;
	bool visible = true;
	bool isbool = false;
	float normalize(float val) {
		return (val-minimumvalue)/(maximumvalue-minimumvalue);
	}
	float inflate(float val) {
		return val*(maximumvalue-minimumvalue)+minimumvalue;
	}
};
class ScopeAudioProcessorEditor : public AudioProcessorEditor, public plugmachine_gui {
public:
	ScopeAudioProcessorEditor(ScopeAudioProcessor&, int paramcount, pluginpreset state, pluginparams params);
	~ScopeAudioProcessorEditor() override;

	void resized() override;

	void newOpenGLContextCreated() override;
	void renderOpenGL() override;
	void openGLContextClosing() override;
	void calcvis();
	void paint(Graphics&) override;

	void timerCallback() override;

	virtual void parameterChanged(const String& parameterID, float newValue) override;
	void mouseMove(const MouseEvent& event) override;
	void mouseExit(const MouseEvent& event) override;
	void mouseDown(const MouseEvent& event) override;
	void mouseDrag(const MouseEvent& event) override;
	void mouseUp(const MouseEvent& event) override;
	void mouseDoubleClick(const MouseEvent& event) override;
	void mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& wheel) override;
	int recalc_hover(float x, float y);

	void openwindow();

	functions::dampendvalue ampdamp;
	std::vector<float> line;
	std::vector<float> bloomline;
	std::vector<float> linedata;
	bool linemode[800];
	int linechannelnum = 0;
	int channelnum = 0;
	int linew = 0;

	bool dontscale = true;
	bool isfullscreen = false;

	knob knobs[10];
	int knobcount = 0;

private:
	ScopeAudioProcessor& audio_processor;

	float settingsopen = 0;

	std::shared_ptr<OpenGLShaderProgram> clearshader;

	OpenGLFrameBuffer framebuffer;
	OpenGLFrameBuffer downscalebuffer;
	std::shared_ptr<OpenGLShaderProgram> lineshader;

	OpenGLTexture noisetex;
	OpenGLTexture basetex;
	functions::dampendvalue griddamp;
	functions::dampendvalue rdamp;
	functions::dampendvalue gdamp;
	functions::dampendvalue bdamp;
	functions::dampendvalue vdamp;
	Colour bgcol = Colour::fromHSV(0.54f,.9f,1.f,1.f);
	std::shared_ptr<OpenGLShaderProgram> baseshader;

	std::shared_ptr<OpenGLShaderProgram> darkenshader;

	int hover = -1;
	int initialdrag = 0;
	float initialvalue = 0;
	bool finemode = false;
	float valueoffset = 0;
	Point<int> dragpos = Point<int>(0,0);
	std::shared_ptr<OpenGLShaderProgram> knobshader;

	settingsfont font;

	float websiteht = -1;
	OpenGLTexture creditstex;
	std::shared_ptr<OpenGLShaderProgram> creditsshader;

	Random random;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ScopeAudioProcessorEditor)
};
