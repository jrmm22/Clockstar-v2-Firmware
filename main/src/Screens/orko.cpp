#include "orko.h"
#include <algorithm>
#include <vec2.hpp>
#include <geometric.hpp>
#include <esp_log.h>
#include "../Util/Services.h"
#include "Devices/Input.h"
#include "Screens/MainMenu/MainMenu.h"
#include "LV_Interface/FSLVGL.h"
#include "Services/SleepMan.h"

Orko::Orko() : imu((IMU*) Services.get(Service::IMU)), reader([this](){ readerFunc(); }, "reader", 2048, 5, 1), data(QueueSize),
				 pitchFilter(filterStrength), rollFilter(filterStrength), queue(4){
	FSLVGL::addToCache("/orko/bg.bin");

	bg = lv_obj_create(*this);
	lv_obj_set_pos(bg, 0, 0);
	lv_obj_set_size(bg, 128, 128);
	lv_obj_set_style_bg_img_src(bg, "S:/orko/bg.bin", LV_STATE_DEFAULT);


	orkoCenter = lv_img_create(bg);
	lv_img_set_src(orkoCenter, "S:/orko/orko.bin");
    #if 0
	bubbleCenter = lv_img_create(bg);
	lv_img_set_src(bubbleCenter, "S:/orko/bubbleCenter.bin");
	bubbleHorizontal = lv_img_create(bg);
	lv_img_set_src(bubbleHorizontal, "S:/orko/bubbleHorizontal.bin");
	lv_obj_set_y(bubbleHorizontal, 103);
	bubbleVertical = lv_img_create(bg);
	lv_img_set_src(bubbleVertical, "S:/orko/bubbleVertical.bin");
	lv_obj_set_x(bubbleVertical, 102);


	markingsCenter = lv_img_create(bg);
	lv_img_set_src(markingsCenter, "S:/orko/markingsCenter.bin");
	lv_obj_set_pos(markingsCenter, 12, 12);
	markingsHorizontal = lv_img_create(bg);
	lv_img_set_src(markingsHorizontal, "S:/orko/markingsHorizontal.bin");
	lv_obj_set_pos(markingsHorizontal, 34, 100);
	markingsVertical = lv_img_create(bg);
	lv_img_set_src(markingsVertical, "S:/orko/markingsVertical.bin");
	lv_obj_set_pos(markingsVertical, 99, 34);
    #endif
}

Orko::~Orko(){
	FSLVGL::removeFromCache("/orko/bg.bin");
}

void Orko::setOrientation(double pitch, double roll){
	pitch = std::clamp(pitch, -AngleConstraint, AngleConstraint);
	roll = std::clamp(roll, -AngleConstraint, AngleConstraint);

	const auto horizontalX = (int16_t) (((roll + AngleConstraint) / (2 * AngleConstraint)) * (HorizontalConstr.max - HorizontalConstr.min) +
										HorizontalConstr.min);
	const auto verticalY = (int16_t) (((pitch + AngleConstraint) / (2 * AngleConstraint)) * (VerticalConstr.max - VerticalConstr.min) + VerticalConstr.min);

	const glm::vec2 vec = { roll / AngleConstraint, pitch / AngleConstraint };
	auto centerVec = vec * (float) CenterConstr;
	if(glm::length(centerVec) > CenterConstr){
		centerVec *= (CenterConstr / glm::length(centerVec));
	}

	lv_obj_set_pos(orkoCenter, (int16_t) (CenterPos + centerVec.x), (int16_t) (CenterPos + centerVec.y));
	//lv_obj_set_x(bubbleHorizontal, horizontalX);
	//lv_obj_set_y(bubbleVertical, verticalY);

}

void Orko::loop(){
	Event evt{};
	if(queue.get(evt, 0)){
		if(evt.facility == Facility::Input){
			auto eventData = (Input::Data*) evt.data;
			if(eventData->btn == Input::Alt && eventData->action == Input::Data::Press){
				free(evt.data);
				transition([](){ return std::make_unique<MainMenu>(); });
				return;
			}
		}
		free(evt.data);
	}

	PitchRoll sample{};
	if(!data.get(sample, 0)){
		return;
	}

	setOrientation(sample.pitch, sample.roll);
}

void Orko::onStart(){
	auto sleep = (SleepMan*) Services.get(Service::Sleep);
	sleep->enAutoSleep(false);

	if(imu == nullptr){
		ESP_LOGE("Orko", "IMU service error\n");
		return;
	}
	reader.start();
	Events::listen(Facility::Input, &queue);
}

void Orko::onStarting(){
	const IMU::Sample reading = imu->getSample();
	const PitchRoll pitchRoll = { -reading.accelY, -reading.accelX };
	pitchFilter.reset(pitchRoll.pitch);
	rollFilter.reset(pitchRoll.roll);
	setOrientation(pitchRoll.pitch, pitchRoll.roll);
}

void Orko::readerFunc(){
	const IMU::Sample reading = imu->getSample();
	PitchRoll pitchRoll = { pitchFilter.update(-reading.accelY), rollFilter.update(-reading.accelX) };
	data.post(pitchRoll);

	vTaskDelay(ReaderDelay);
}

void Orko::onStop(){
	reader.stop();
	Events::unlisten(&queue);

	auto sleep = (SleepMan*) Services.get(Service::Sleep);
	sleep->enAutoSleep(true);
}
