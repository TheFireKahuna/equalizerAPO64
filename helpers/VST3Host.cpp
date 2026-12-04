/*
    This file is part of Equalizer APO, a system-wide equalizer.
    Copyright (C) 2017  Jonas Thedering

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include "stdafx.h"
#include <atomic>
#include <map>
#include <memory>
#include <mutex>

// VST3 SDK (>= 3.7). Only the "pluginterfaces" part is used, plus the IID definitions
// from public.sdk/source/vst/vstinitiids.cpp, pluginterfaces/base/funknown.cpp and coreiids.cpp.
#include "pluginterfaces/base/ftypes.h"
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/vsttypes.h"
#include "helpers/LogHelper.h"
#include "VST3Host.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace
{
	// ------------------------------------------------------------- tiny helpers
	template<class T>
	class Ref
	{
	public:
		Ref() {}
		Ref(const Ref&) = delete;
		Ref& operator=(const Ref&) = delete;
		~Ref() { reset(); }

		T* get() const { return p; }
		T* operator->() const { return p; }
		explicit operator bool() const { return p != nullptr; }
		// receives a new reference (released from the old one)
		T** put() { reset(); return &p; }
		void reset()
		{
			if (p != nullptr)
			{
				p->release();
				p = nullptr;
			}
		}

	private:
		T* p = nullptr;
	};

	template<class I>
	bool queryInto(FUnknown* object, Ref<I>& out)
	{
		if (object == nullptr)
			return false;
		return object->queryInterface(I::iid, (void**)out.put()) == kResultOk && out.get() != nullptr;
	}

	bool isIid(const TUID requested, const FUID& iid)
	{
		return std::memcmp(requested, iid.toTUID(), sizeof(TUID)) == 0;
	}

#define HOST_REFCOUNT \
	std::atomic<uint32> refCount{1}; \
	uint32 PLUGIN_API addRef() override { return ++refCount; } \
	uint32 PLUGIN_API release() override { uint32 r = --refCount; if (r == 0) delete this; return r; }

	std::string utf16ToUtf8(const TChar* s, int maxLen)
	{
		std::wstring w;
		for (int i = 0; i < maxLen && s[i] != 0; i++)
			w.push_back((wchar_t)s[i]);
		if (w.empty())
			return std::string();
		int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
		std::string r(n, '\0');
		WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &r[0], n, NULL, NULL);
		return r;
	}

	// -------------------------------------------------------------- IBStream
	class MemoryStream : public IBStream
	{
	public:
		MemoryStream() {}
		MemoryStream(const uint8_t* d, size_t n) : data(d, d + n) {}

		tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override
		{
			if (isIid(_iid, FUnknown::iid) || isIid(_iid, IBStream::iid))
			{
				addRef();
				*obj = static_cast<IBStream*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		HOST_REFCOUNT

		tresult PLUGIN_API read(void* buffer, int32 numBytes, int32* numBytesRead = nullptr) override
		{
			if (buffer == nullptr || numBytes < 0)
				return kInvalidArgument;
			size_t avail = pos < data.size() ? data.size() - pos : 0;
			size_t n = (size_t)numBytes < avail ? (size_t)numBytes : avail;
			if (n > 0)
				std::memcpy(buffer, data.data() + pos, n);
			pos += n;
			if (numBytesRead)
				*numBytesRead = (int32)n;
			return kResultOk;
		}
		tresult PLUGIN_API write(void* buffer, int32 numBytes, int32* numBytesWritten = nullptr) override
		{
			if (buffer == nullptr || numBytes < 0)
				return kInvalidArgument;
			if (pos + (size_t)numBytes > data.size())
				data.resize(pos + (size_t)numBytes);
			if (numBytes > 0)
				std::memcpy(data.data() + pos, buffer, (size_t)numBytes);
			pos += (size_t)numBytes;
			if (numBytesWritten)
				*numBytesWritten = numBytes;
			return kResultOk;
		}
		tresult PLUGIN_API seek(int64 p, int32 mode, int64* result = nullptr) override
		{
			int64 target;
			switch (mode)
			{
			case kIBSeekSet: target = p; break;
			case kIBSeekCur: target = (int64)pos + p; break;
			case kIBSeekEnd: target = (int64)data.size() + p; break;
			default: return kInvalidArgument;
			}
			if (target < 0)
				return kInvalidArgument;
			pos = (size_t)target;
			if (result)
				*result = target;
			return kResultOk;
		}
		tresult PLUGIN_API tell(int64* p) override
		{
			if (p == nullptr)
				return kInvalidArgument;
			*p = (int64)pos;
			return kResultOk;
		}

		void rewind() { pos = 0; }

		std::vector<uint8_t> data;
		size_t pos = 0;
	};

	// -------------------------------------------------- IAttributeList / IMessage
	class HostAttributeList : public IAttributeList
	{
	public:
		tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override
		{
			if (isIid(_iid, FUnknown::iid) || isIid(_iid, IAttributeList::iid))
			{
				addRef();
				*obj = static_cast<IAttributeList*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		HOST_REFCOUNT

		tresult PLUGIN_API setInt(AttrID id, int64 value) override { Item& i = items[id]; i = Item(); i.type = 0; i.i = value; return kResultOk; }
		tresult PLUGIN_API getInt(AttrID id, int64& value) override
		{
			auto it = items.find(id);
			if (it == items.end() || it->second.type != 0) return kResultFalse;
			value = it->second.i;
			return kResultOk;
		}
		tresult PLUGIN_API setFloat(AttrID id, double value) override { Item& i = items[id]; i = Item(); i.type = 1; i.f = value; return kResultOk; }
		tresult PLUGIN_API getFloat(AttrID id, double& value) override
		{
			auto it = items.find(id);
			if (it == items.end() || it->second.type != 1) return kResultFalse;
			value = it->second.f;
			return kResultOk;
		}
		tresult PLUGIN_API setString(AttrID id, const TChar* string) override
		{
			Item& i = items[id];
			i = Item();
			i.type = 2;
			for (int k = 0; string != nullptr && string[k] != 0 && k < 4096; k++)
				i.s.push_back(string[k]);
			return kResultOk;
		}
		tresult PLUGIN_API getString(AttrID id, TChar* string, uint32 sizeInBytes) override
		{
			auto it = items.find(id);
			if (it == items.end() || it->second.type != 2 || sizeInBytes < sizeof(TChar)) return kResultFalse;
			size_t cap = sizeInBytes / sizeof(TChar) - 1;
			size_t n = it->second.s.size() < cap ? it->second.s.size() : cap;
			for (size_t k = 0; k < n; k++)
				string[k] = it->second.s[k];
			string[n] = 0;
			return kResultOk;
		}
		tresult PLUGIN_API setBinary(AttrID id, const void* data, uint32 sizeInBytes) override
		{
			Item& i = items[id];
			i = Item();
			i.type = 3;
			i.b.assign((const uint8_t*)data, (const uint8_t*)data + sizeInBytes);
			return kResultOk;
		}
		tresult PLUGIN_API getBinary(AttrID id, const void*& data, uint32& sizeInBytes) override
		{
			auto it = items.find(id);
			if (it == items.end() || it->second.type != 3) return kResultFalse;
			data = it->second.b.data();
			sizeInBytes = (uint32)it->second.b.size();
			return kResultOk;
		}

	private:
		struct Item
		{
			int type = 0;
			int64 i = 0;
			double f = 0;
			std::vector<TChar> s;
			std::vector<uint8_t> b;
		};
		std::map<std::string, Item> items;
	};

	class HostMessage : public IMessage
	{
	public:
		HostMessage() { attributes = new HostAttributeList(); }
		~HostMessage() { attributes->release(); }

		tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override
		{
			if (isIid(_iid, FUnknown::iid) || isIid(_iid, IMessage::iid))
			{
				addRef();
				*obj = static_cast<IMessage*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		HOST_REFCOUNT

		FIDString PLUGIN_API getMessageID() override { return messageId.c_str(); }
		void PLUGIN_API setMessageID(FIDString id) override { messageId = id != nullptr ? id : ""; }
		IAttributeList* PLUGIN_API getAttributes() override { return attributes; }

	private:
		std::string messageId;
		HostAttributeList* attributes;
	};

	// ----------------------------------------------------- parameter changes
	class ParamQueue : public IParamValueQueue
	{
	public:
		tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override
		{
			if (isIid(_iid, FUnknown::iid) || isIid(_iid, IParamValueQueue::iid))
			{
				*obj = static_cast<IParamValueQueue*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		// owned by ParamChanges, lifetime is managed by the host
		uint32 PLUGIN_API addRef() override { return 1; }
		uint32 PLUGIN_API release() override { return 1; }

		ParamID PLUGIN_API getParameterId() override { return id; }
		int32 PLUGIN_API getPointCount() override { return (int32)points.size(); }
		tresult PLUGIN_API getPoint(int32 index, int32& sampleOffset, ParamValue& value) override
		{
			if (index < 0 || index >= (int32)points.size())
				return kResultFalse;
			sampleOffset = points[index].first;
			value = points[index].second;
			return kResultTrue;
		}
		tresult PLUGIN_API addPoint(int32 sampleOffset, ParamValue value, int32& index) override
		{
			points.push_back(std::make_pair(sampleOffset, value));
			index = (int32)points.size() - 1;
			return kResultTrue;
		}

		ParamID id = 0;
		std::vector<std::pair<int32, ParamValue>> points;
	};

	class ParamChanges : public IParameterChanges
	{
	public:
		tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override
		{
			if (isIid(_iid, FUnknown::iid) || isIid(_iid, IParameterChanges::iid))
			{
				*obj = static_cast<IParameterChanges*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		uint32 PLUGIN_API addRef() override { return 1; }
		uint32 PLUGIN_API release() override { return 1; }

		int32 PLUGIN_API getParameterCount() override { return (int32)used; }
		IParamValueQueue* PLUGIN_API getParameterData(int32 index) override
		{
			return index >= 0 && (size_t)index < used ? queues[index].get() : nullptr;
		}
		IParamValueQueue* PLUGIN_API addParameterData(const ParamID& id, int32& index) override
		{
			for (size_t i = 0; i < used; i++)
				if (queues[i]->id == id)
				{
					index = (int32)i;
					return queues[i].get();
				}
			if (used == queues.size())
				queues.push_back(std::unique_ptr<ParamQueue>(new ParamQueue()));
			queues[used]->id = id;
			queues[used]->points.clear();
			index = (int32)used;
			return queues[used++].get();
		}

		void clear() { used = 0; }
		void addValue(ParamID id, ParamValue value)
		{
			int32 index;
			IParamValueQueue* q = addParameterData(id, index);
			int32 pointIndex;
			q->addPoint(0, value, pointIndex);
		}

		std::vector<std::unique_ptr<ParamQueue>> queues;
		size_t used = 0;
	};

	class EmptyEventList : public IEventList
	{
	public:
		tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override
		{
			if (isIid(_iid, FUnknown::iid) || isIid(_iid, IEventList::iid))
			{
				*obj = static_cast<IEventList*>(this);
				return kResultOk;
			}
			*obj = nullptr;
			return kNoInterface;
		}
		uint32 PLUGIN_API addRef() override { return 1; }
		uint32 PLUGIN_API release() override { return 1; }
		int32 PLUGIN_API getEventCount() override { return 0; }
		tresult PLUGIN_API getEvent(int32, Event&) override { return kResultFalse; }
		tresult PLUGIN_API addEvent(Event&) override { return kResultFalse; }
	};
}

// =============================================================================
struct VST3Host::Impl : public IHostApplication, public IComponentHandler, public IComponentHandler2, public IPlugFrame
{
	Impl(void* (* factoryProc)(), bool createController) : factoryProc(factoryProc), wantController(createController) {}

	// FUnknown for the combined host object -------------------------------
	tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override
	{
		if (isIid(_iid, FUnknown::iid) || isIid(_iid, IHostApplication::iid))
			*obj = static_cast<IHostApplication*>(this);
		else if (isIid(_iid, IComponentHandler::iid))
			*obj = static_cast<IComponentHandler*>(this);
		else if (isIid(_iid, IComponentHandler2::iid))
			*obj = static_cast<IComponentHandler2*>(this);
		else if (isIid(_iid, IPlugFrame::iid))
			*obj = static_cast<IPlugFrame*>(this);
		else
		{
			*obj = nullptr;
			return kNoInterface;
		}
		return kResultOk;
	}
	// lifetime is owned by VST3Host
	uint32 PLUGIN_API addRef() override { return 1000; }
	uint32 PLUGIN_API release() override { return 1000; }

	// IHostApplication ------------------------------------------------------
	tresult PLUGIN_API getName(String128 name) override
	{
		const char* s = "Equalizer APO";
		int i = 0;
		for (; s[i] != 0 && i < 127; i++)
			name[i] = (TChar)s[i];
		name[i] = 0;
		return kResultOk;
	}
	tresult PLUGIN_API createInstance(TUID cid, TUID _iid, void** obj) override
	{
		if (isIid(cid, IMessage::iid) && isIid(_iid, IMessage::iid))
		{
			*obj = static_cast<IMessage*>(new HostMessage());
			return kResultOk;
		}
		if (isIid(cid, IAttributeList::iid) && isIid(_iid, IAttributeList::iid))
		{
			*obj = static_cast<IAttributeList*>(new HostAttributeList());
			return kResultOk;
		}
		*obj = nullptr;
		return kResultFalse;
	}

	// IComponentHandler -----------------------------------------------------
	tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; }
	tresult PLUGIN_API performEdit(ParamID id, ParamValue value) override
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		pending.push_back(std::make_pair(id, value));
		pendingCount.store((int)pending.size());
		return kResultOk;
	}
	tresult PLUGIN_API endEdit(ParamID) override
	{
		notifyAutomate();
		return kResultOk;
	}
	tresult PLUGIN_API restartComponent(int32 flags) override
	{
		if (flags & kParamValuesChanged)
			notifyAutomate();
		return kResultTrue;
	}
	// IComponentHandler2 ----------------------------------------------------
	tresult PLUGIN_API setDirty(TBool) override
	{
		notifyAutomate();
		return kResultOk;
	}
	tresult PLUGIN_API requestOpenEditor(FIDString) override { return kResultFalse; }
	tresult PLUGIN_API startGroupEdit() override { return kResultOk; }
	tresult PLUGIN_API finishGroupEdit() override { return kResultOk; }

	// IPlugFrame ------------------------------------------------------------
	tresult PLUGIN_API resizeView(IPlugView* v, ViewRect* newSize) override
	{
		if (newSize == nullptr)
			return kInvalidArgument;

		int w = newSize->right - newSize->left;
		int h = newSize->bottom - newSize->top;
		if (w <= 0 || h <= 0 || w > 16384 || h > 16384)
			return kInvalidArgument;

		// Plug-ins often call resizeView() again from inside onSize(); without a guard that recurses until the stack overflows.
		if (inResize)
			return kResultTrue;
		inResize = true;

		if (resizeFunc)
			resizeFunc(w, h);
		if (v != nullptr)
			v->onSize(newSize);

		inResize = false;
		return kResultTrue;
	}

	void notifyAutomate()
	{
		if (automateFunc)
			automateFunc();
	}

	// ----------------------------------------------------------------------
	void* (* factoryProc)();
	bool wantController;

	Ref<IPluginFactory> factory;
	Ref<IComponent> component;
	Ref<IAudioProcessor> processor;
	Ref<IEditController> controller;
	Ref<Steinberg::Vst::IConnectionPoint> componentPoint;
	Ref<Steinberg::Vst::IConnectionPoint> controllerPoint;
	Ref<IPlugView> view;
	bool controllerIsSeparate = false;
	bool componentInitialized = false;

	std::string className;
	int uid = 0;
	int inChannels = 0;
	int outChannels = 0;
	int inBusCount = 0;
	int outBusCount = 0;
	bool use64 = false;
	bool prepared = false;
	bool active = false;
	bool processing = false;
	int maxBlock = 512;
	double sampleRate = 48000.0;
	int64 projectSamples = 0;

	std::vector<AudioBusBuffers> inBuses;
	std::vector<AudioBusBuffers> outBuses;
	std::vector<double> convIn, convOut; // float <-> double conversion for 64 bit plugins
	std::vector<double*> convInPtrs, convOutPtrs;
	ProcessContext context;
	EmptyEventList emptyEvents;
	ParamChanges inChanges;
	ParamChanges outChanges;

	std::mutex pendingMutex;
	std::vector<std::pair<ParamID, ParamValue>> pending;
	std::atomic<int> pendingCount{0};

	std::function<void()> automateFunc;
	std::function<void(int, int)> resizeFunc;
	bool inResize = false;

	FUnknown* hostUnknown() { return static_cast<FUnknown*>(static_cast<IHostApplication*>(this)); }

	void applyBusActivation()
	{
		int ins = component->getBusCount(kAudio, kInput);
		int outs = component->getBusCount(kAudio, kOutput);
		inBusCount = ins < 0 ? 0 : ins;
		outBusCount = outs < 0 ? 0 : outs;

		inChannels = outChannels = 0;
		for (int i = 0; i < inBusCount; i++)
		{
			BusInfo info = {};
			bool ok = component->getBusInfo(kAudio, kInput, i, info) == kResultOk;
			component->activateBus(kAudio, kInput, i, (i == 0 && ok) ? 1 : 0);
			if (i == 0 && ok)
				inChannels = info.channelCount;
		}
		for (int i = 0; i < outBusCount; i++)
		{
			BusInfo info = {};
			bool ok = component->getBusInfo(kAudio, kOutput, i, info) == kResultOk;
			component->activateBus(kAudio, kOutput, i, (i == 0 && ok) ? 1 : 0);
			if (i == 0 && ok)
				outChannels = info.channelCount;
		}

		inBuses.assign(inBusCount, AudioBusBuffers());
		outBuses.assign(outBusCount, AudioBusBuffers());
		for (auto& b : inBuses) { b.numChannels = 0; b.silenceFlags = 0; b.channelBuffers32 = nullptr; }
		for (auto& b : outBuses) { b.numChannels = 0; b.silenceFlags = 0; b.channelBuffers32 = nullptr; }
	}

	bool create()
	{
		if (factoryProc == nullptr)
			return false;

		IPluginFactory* f = (IPluginFactory*)factoryProc();
		if (f == nullptr)
			return false;
		*factory.put() = f; // GetPluginFactory returns an owned reference

		int32 classCount = factory->countClasses();
		TUID cid = {};
		bool found = false;
		for (int32 i = 0; i < classCount && !found; i++)
		{
			PClassInfo info;
			if (factory->getClassInfo(i, &info) == kResultOk && std::strcmp(info.category, kVstAudioEffectClass) == 0)
			{
				std::memcpy(cid, info.cid, sizeof(TUID));
				className = info.name;
				uid = 0;
				for (int k = 0; k < 16; k++)
					uid = uid * 31 + (unsigned char)info.cid[k];
				found = true;
			}
		}
		if (!found)
			return false;

		if (factory->createInstance(cid, IComponent::iid, (void**)component.put()) != kResultOk || !component)
			return false;

		if (component->initialize(hostUnknown()) != kResultOk)
			return false;
		componentInitialized = true;

		if (!queryInto(component.get(), processor))
			return false;

		applyBusActivation();

		if (processor->canProcessSampleSize(kSample64) == kResultTrue)
			use64 = true;

		if (wantController)
		{
			// single component effects implement the controller interface themselves
			if (!queryInto(component.get(), controller))
			{
				TUID controllerCid = {};
				if (component->getControllerClassId(controllerCid) == kResultTrue)
				{
					if (factory->createInstance(controllerCid, IEditController::iid, (void**)controller.put()) == kResultOk && controller)
					{
						controllerIsSeparate = true;
						if (controller->initialize(hostUnknown()) != kResultOk)
						{
							controller.reset();
							controllerIsSeparate = false;
						}
					}
				}
			}

			if (controller)
			{
				controller->setComponentHandler(static_cast<IComponentHandler*>(this));

				if (queryInto(component.get(), componentPoint) && queryInto(controller.get(), controllerPoint)
					&& componentPoint.get() != controllerPoint.get())
				{
					componentPoint->connect(controllerPoint.get());
					controllerPoint->connect(componentPoint.get());
				}
				else
				{
					componentPoint.reset();
					controllerPoint.reset();
				}

				// let the controller learn the component's initial state
				MemoryStream s;
				if (component->getState(&s) == kResultOk)
				{
					s.rewind();
					controller->setComponentState(&s);
				}
			}
		}

		return true;
	}

	void deactivate()
	{
		if (processing)
		{
			processor->setProcessing(false);
			processing = false;
		}
		if (active)
		{
			component->setActive(false);
			active = false;
		}
	}

	void activate()
	{
		if (!active)
		{
			component->setActive(true);
			active = true;
		}
	}

	void doPrepare(float sr, int blockSize)
	{
		deactivate();

		sampleRate = sr;
		maxBlock = blockSize;

		ProcessSetup setup;
		setup.processMode = kRealtime;
		setup.symbolicSampleSize = use64 ? kSample64 : kSample32;
		setup.maxSamplesPerBlock = blockSize;
		setup.sampleRate = sr;
		processor->setupProcessing(setup);

		std::memset(&context, 0, sizeof(context));
		context.sampleRate = sr;
		context.tempo = 120.0;
		context.timeSigNumerator = 4;
		context.timeSigDenominator = 4;
		context.state = ProcessContext::kPlaying | ProcessContext::kTempoValid | ProcessContext::kTimeSigValid;
		projectSamples = 0;

		if (use64)
		{
			convIn.assign((size_t)(inChannels > 0 ? inChannels : 1) * blockSize, 0.0);
			convOut.assign((size_t)(outChannels > 0 ? outChannels : 1) * blockSize, 0.0);
			convInPtrs.assign(inChannels > 0 ? inChannels : 1, nullptr);
			convOutPtrs.assign(outChannels > 0 ? outChannels : 1, nullptr);
			for (int c = 0; c < inChannels; c++)
				convInPtrs[c] = convIn.data() + (size_t)c * blockSize;
			for (int c = 0; c < outChannels; c++)
				convOutPtrs[c] = convOut.data() + (size_t)c * blockSize;
		}

		prepared = true;
	}

	void doStart()
	{
		if (!prepared)
			doPrepare((float)sampleRate, maxBlock);
		activate();
		if (!processing)
		{
			processor->setProcessing(true);
			processing = true;
		}
	}

	template<class T>
	void run(T** inputs, T** outputs, int frames)
	{
		// parameter edits from the plug-in GUI are handed to the processor with the next block
		bool haveParams = false;
		if (pendingCount.load(std::memory_order_relaxed) > 0)
		{
			std::lock_guard<std::mutex> lock(pendingMutex);
			inChanges.clear();
			for (auto& p : pending)
				inChanges.addValue(p.first, p.second);
			pending.clear();
			pendingCount.store(0);
			haveParams = true;
		}

		ProcessData data = {};
		data.processMode = kRealtime;
		data.symbolicSampleSize = use64 ? kSample64 : kSample32;
		data.numSamples = frames;
		data.numInputs = inBusCount;
		data.numOutputs = outBusCount;

		if (inBusCount > 0)
		{
			inBuses[0].numChannels = inChannels;
			inBuses[0].silenceFlags = 0;
			if (use64)
				inBuses[0].channelBuffers64 = (Sample64**)inputs;
			else
				inBuses[0].channelBuffers32 = (Sample32**)inputs;
		}
		if (outBusCount > 0)
		{
			outBuses[0].numChannels = outChannels;
			outBuses[0].silenceFlags = 0;
			if (use64)
				outBuses[0].channelBuffers64 = (Sample64**)outputs;
			else
				outBuses[0].channelBuffers32 = (Sample32**)outputs;
		}
		data.inputs = inBusCount > 0 ? inBuses.data() : nullptr;
		data.outputs = outBusCount > 0 ? outBuses.data() : nullptr;
		data.inputEvents = &emptyEvents;
		data.outputEvents = nullptr;
		data.inputParameterChanges = haveParams ? &inChanges : nullptr;
		if (controller)
		{
			outChanges.clear();
			data.outputParameterChanges = &outChanges;
		}
		data.processContext = &context;

		processor->process(data);

		context.projectTimeSamples = projectSamples;
		projectSamples += frames;

		// output parameters (meters, gain reduction, ...) are forwarded to the controller so the GUI follows
		if (controller)
		{
			for (size_t i = 0; i < outChanges.used; i++)
			{
				ParamQueue* q = outChanges.queues[i].get();
				if (!q->points.empty())
					controller->setParamNormalized(q->id, q->points.back().second);
			}
		}
	}

	void flushPendingParameters()
	{
		if (pendingCount.load() == 0 || !processor)
			return;

		doStart();

		// a short block of silence carries the queued parameter changes into the processor
		int frames = maxBlock < 256 ? maxBlock : 256;
		if (use64)
		{
			std::fill(convIn.begin(), convIn.end(), 0.0);
			run<double>(convInPtrs.data(), convOutPtrs.data(), frames);
		}
		else
		{
			std::vector<float> in((size_t)(inChannels > 0 ? inChannels : 1) * frames, 0.0f);
			std::vector<float> out((size_t)(outChannels > 0 ? outChannels : 1) * frames, 0.0f);
			std::vector<float*> inP(inChannels > 0 ? inChannels : 1), outP(outChannels > 0 ? outChannels : 1);
			for (int c = 0; c < inChannels; c++) inP[c] = in.data() + (size_t)c * frames;
			for (int c = 0; c < outChannels; c++) outP[c] = out.data() + (size_t)c * frames;
			run<float>(inP.data(), outP.data(), frames);
		}
	}

	void shutdown()
	{
		if (view)
		{
			view->removed();
			view->setFrame(nullptr);
			view.reset();
		}

		if (processor)
			deactivate();

		if (componentPoint && controllerPoint)
		{
			componentPoint->disconnect(controllerPoint.get());
			controllerPoint->disconnect(componentPoint.get());
		}
		componentPoint.reset();
		controllerPoint.reset();

		if (controller)
		{
			controller->setComponentHandler(nullptr);
			if (controllerIsSeparate)
				controller->terminate();
			controller.reset();
		}

		processor.reset();
		if (component)
		{
			if (componentInitialized)
				component->terminate();
			component.reset();
		}
		factory.reset();
	}
};

// =============================================================================
VST3Host::VST3Host(void* (* factoryProc)(), bool createController)
	: impl(new Impl(factoryProc, createController))
{
}

VST3Host::~VST3Host()
{
	impl->shutdown();
	delete impl;
}

bool VST3Host::initialize()
{
	return impl->create();
}

int VST3Host::numInputs() const { return impl->inChannels; }
int VST3Host::numOutputs() const { return impl->outChannels; }
bool VST3Host::canProcessDouble() const { return impl->use64; }
int VST3Host::uniqueId() const { return impl->uid; }

int VST3Host::latencySamples() const
{
	return impl->processor ? (int)impl->processor->getLatencySamples() : 0;
}

std::wstring VST3Host::name() const
{
	int n = MultiByteToWideChar(CP_UTF8, 0, impl->className.c_str(), -1, NULL, 0);
	if (n <= 1)
		return L"";
	std::wstring w(n - 1, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, impl->className.c_str(), -1, &w[0], n);
	return w;
}

void VST3Host::prepare(float sampleRate, int maxBlockSize)
{
	if (impl->processor)
		impl->doPrepare(sampleRate, maxBlockSize);
}

void VST3Host::start()
{
	if (impl->processor)
		impl->doStart();
}

void VST3Host::stop()
{
	if (impl->processor)
		impl->deactivate();
}

void VST3Host::processFloat(float** inputs, float** outputs, int frameCount)
{
	if (!impl->processor || !impl->processing)
		return;

	if (!impl->use64)
	{
		impl->run<float>(inputs, outputs, frameCount);
		return;
	}

	// plug-in prefers 64 bit: convert
	for (int c = 0; c < impl->inChannels; c++)
		for (int i = 0; i < frameCount; i++)
			impl->convInPtrs[c][i] = inputs[c][i];
	impl->run<double>(impl->convInPtrs.data(), impl->convOutPtrs.data(), frameCount);
	for (int c = 0; c < impl->outChannels; c++)
		for (int i = 0; i < frameCount; i++)
			outputs[c][i] = (float)impl->convOutPtrs[c][i];
}

void VST3Host::processDouble(double** inputs, double** outputs, int frameCount)
{
	if (!impl->processor || !impl->processing || !impl->use64)
		return;

	impl->run<double>(inputs, outputs, frameCount);
}

void VST3Host::getState(std::vector<uint8_t>& data)
{
	data.clear();
	if (!impl->component)
		return;

	impl->flushPendingParameters();

	MemoryStream comp, ctrl;
	impl->component->getState(&comp);
	if (impl->controller)
		impl->controller->getState(&ctrl);

	auto put32 = [&data](uint32_t v) {
		for (int i = 0; i < 4; i++)
			data.push_back((uint8_t)(v >> (8 * i)));
	};

	data.push_back('E'); data.push_back('A'); data.push_back('P'); data.push_back('3');
	put32(1);
	put32((uint32_t)comp.data.size());
	data.insert(data.end(), comp.data.begin(), comp.data.end());
	put32((uint32_t)ctrl.data.size());
	data.insert(data.end(), ctrl.data.begin(), ctrl.data.end());
}

void VST3Host::setState(const uint8_t* data, size_t size)
{
	if (!impl->component || data == nullptr || size == 0)
		return;

	const uint8_t* compData = data;
	size_t compSize = size;
	const uint8_t* ctrlData = nullptr;
	size_t ctrlSize = 0;

	auto get32 = [](const uint8_t* p) {
		return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
	};

	if (size >= 16 && data[0] == 'E' && data[1] == 'A' && data[2] == 'P' && data[3] == '3')
	{
		size_t offset = 8; // magic + version
		uint32_t cs = get32(data + offset);
		offset += 4;
		if (offset + cs + 4 <= size)
		{
			compData = data + offset;
			compSize = cs;
			offset += cs;
			uint32_t ks = get32(data + offset);
			offset += 4;
			if (offset + ks <= size)
			{
				ctrlData = data + offset;
				ctrlSize = ks;
			}
		}
		else
			return; // truncated
	}

	MemoryStream comp(compData, compSize);
	impl->component->setState(&comp);

	if (impl->controller)
	{
		comp.rewind();
		impl->controller->setComponentState(&comp);
		if (ctrlData != nullptr && ctrlSize > 0)
		{
			MemoryStream ctrl(ctrlData, ctrlSize);
			impl->controller->setState(&ctrl);
		}
	}
}

bool VST3Host::openEditor(void* hwnd, int* width, int* height)
{
	if (!impl->controller)
		return false;

	closeEditor();

	IPlugView* v = impl->controller->createView(ViewType::kEditor);
	if (v == nullptr)
		return false;
	*impl->view.put() = v;

	if (impl->view->isPlatformTypeSupported(kPlatformTypeHWND) != kResultTrue)
	{
		impl->view.reset();
		return false;
	}

	impl->view->setFrame(static_cast<IPlugFrame*>(impl));
	if (impl->view->attached(hwnd, kPlatformTypeHWND) != kResultOk)
	{
		impl->view->setFrame(nullptr);
		impl->view.reset();
		return false;
	}

	ViewRect rect = {};
	int w = 400, h = 300;
	if (impl->view->getSize(&rect) == kResultOk)
	{
		int rw = rect.right - rect.left;
		int rh = rect.bottom - rect.top;
		if (rw > 0 && rh > 0 && rw <= 16384 && rh <= 16384)
		{
			w = rw;
			h = rh;
		}
	}
	*width = w;
	*height = h;

	return true;
}

void VST3Host::closeEditor()
{
	if (impl->view)
	{
		impl->view->removed();
		impl->view->setFrame(nullptr);
		impl->view.reset();
	}
}

void VST3Host::setAutomateFunc(std::function<void()> func)
{
	impl->automateFunc = func;
}

void VST3Host::setResizeFunc(std::function<void(int, int)> func)
{
	impl->resizeFunc = func;
}
