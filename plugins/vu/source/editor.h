#pragma once
#include "includes.h"
#include "processor.h"
#include "functions.h"
using namespace gl;

#define PADDING 2
#define MARGIN 2
#define SW 200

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
	bool isbool = false;
	float normalize(float val) {
		return (val-minimumvalue)/(maximumvalue-minimumvalue);
	}
	float inflate(float val) {
		return val*(maximumvalue-minimumvalue)+minimumvalue;
	}
};

class VUAudioProcessorEditor : public AudioProcessorEditor, public plugmachine_gui {
public:
	VUAudioProcessorEditor(VUAudioProcessor&, int paramcount, pluginpreset state, potentiometer pots[]);
	~VUAudioProcessorEditor() override;

	void newOpenGLContextCreated() override;
	void renderOpenGL() override;
	void openGLContextClosing() override;
	void paint(Graphics&) override;
	void resized() override;

	void timerCallback() override;
	virtual void parameterChanged(const String& parameterID, float newValue);

	void mouseMove(const MouseEvent& event) override;
	void mouseExit(const MouseEvent& event) override;
	void mouseDown(const MouseEvent& event) override;
	void mouseDrag(const MouseEvent& event) override;
	void mouseUp(const MouseEvent& event) override;
	void mouseDoubleClick(const MouseEvent& event) override;
	void mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& wheel) override;
	int recalc_hover(float x, float y);

	float leftvu = 0;
	float rightvu = 0;
	float leftrms = 0;
	float rightrms = 0;
	float leftvelocity = 0;
	float rightvelocity = 0;
	float multiplier = 1;

	bool leftpeak = false;
	bool rightpeak = false;
	float leftpeaklerp = 0;
	float rightpeaklerp = 0;
	float leftpeakvelocity = 0;
	float rightpeakvelocity = 0;
	int lefthold = 0;
	int righthold = 0;

	float stereodamp = 0;
	float stereovelocity = 0;

	int bypassdetection = 0;
	bool dontscale = true;

	knob knobs[4];
	int knobcount = 4;
private:
	VUAudioProcessor& audio_processor;

	float settingsopen = 0;

	std::shared_ptr<OpenGLShaderProgram> vushader;
	OpenGLTexture vutex;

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

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VUAudioProcessorEditor)
};
