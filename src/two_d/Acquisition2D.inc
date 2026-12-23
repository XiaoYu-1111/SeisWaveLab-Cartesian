// Private implementation fragment, included once by Simulation2D.cpp.
// Validate each receiver against the current grid before replacing GPU indices.
inline void syncReceiversToGpu() {
    std::vector<int> receiverIndices;
    receiverIndices.reserve(acquisition2D.receivers.size());
    for (const ReceiverPosition2D& receiver : acquisition2D.receivers) {
        if (receiver.x < 0 || receiver.x >= simulationContext2D.NX || receiver.y < 0 || receiver.y >= simulationContext2D.NZ) {
            throw std::invalid_argument("Receiver coordinates are outside the model; redeploy the receiver array");
        }
        receiverIndices.push_back(receiver.y * simulationContext2D.NX + receiver.x);
    }
    updateGpuReceivers(gpuData2D, receiverIndices);
    simulationContext2D.rcv_grid_idx = std::move(receiverIndices);
    simulationContext2D.num_rcv = static_cast<int>(simulationContext2D.rcv_grid_idx.size());
    acquisition2D.numChannels = simulationContext2D.num_rcv;
    clearLiveMonitor2D();
}

// Explicitly starting acquisition returns the open viewer to the current data source.
inline void followCurrentCapture2D() {
    recordViewer2D.isOpen=true;recordViewer2D.dataSource=0;recordViewer2D.currentSource=2;recordViewer2D.fitRequest=true;
}

// Monitor the current receiver mesh once per compute batch; this bounded ring is not formal acquisition.
inline void appendLiveReceiverSamples2D() {
    const int channels=simulationContext2D.num_rcv;
    if(channels<1||currentIt2D<=0) return;
    auto& live=liveMonitor2D;
    if(live.channels!=channels||currentIt2D<=live.lastStep) clearLiveMonitor2D();
    if(live.channels!=channels) {
        live.channels=channels;live.vx.resize(std::size_t(channels)*LiveMonitor2D::capacity);
        live.vz.resize(live.vx.size());live.times.resize(LiveMonitor2D::capacity);
    }
    std::vector<float> vx(channels),vz(channels);
    recordReceiverStepOnGpu(gpuData2D,channels,vx.data(),vz.data());
    const auto offset=std::size_t(live.next)*channels;
    std::copy(vx.begin(),vx.end(),live.vx.begin()+offset);std::copy(vz.begin(),vz.end(),live.vz.begin()+offset);
    live.times[live.next]=(currentIt2D-.5)*simulationContext2D.dt;
    live.lastStep=currentIt2D;live.next=(live.next+1)%LiveMonitor2D::capacity;
    live.count=std::min(live.count+1,LiveMonitor2D::capacity);++live.revision;
    recordViewer2D.currentSource=1;
}

// Publish display copies at a bounded rate, and always flush the final captured sample.
inline void publishCurrentReceiverRecords2D(bool force=false) {
    auto& viewer=recordViewer2D;const auto& capture=acquisition2D;
    const bool freshCapture=publishedCaptureRevision2D!=capture.captureRevision;
    const bool completed=captureWasRecording2D&&!capture.isRecording;captureWasRecording2D=capture.isRecording;
    const bool lastShotFrame=capture.isRecording&&currentIt2D>=simulationContext2D.nt;
    const double now=ImGui::GetTime();
    if(!force&&!freshCapture&&!completed&&!lastShotFrame&&now-lastRecordPublish2D<.066) return;
    if(!viewer.isOpen&&!force) return;
    lastRecordPublish2D=now;
    const int before=displayedRecordSource2D(viewer);
    if(freshCapture) {
        viewer.captureRecords={};publishedCaptureRevision2D=capture.captureRevision;publishedCaptureSamples2D=0;
        ++viewer.captureRevision;
    }
    if(capture.isRecording||capture.capturedSamples>0) {
        if(freshCapture||publishedCaptureSamples2D!=capture.capturedSamples) {
            const std::vector<std::vector<float>>* raw[]={&capture.recorded_vz,&capture.recorded_vx};
            for(int k=0;k<2;++k) {
                auto& record=viewer.captureRecords[k];
                record.name=k==0?"Current 2D capture / Vz":"Current 2D capture / Vx";
                record.units="m/s";record.sampleInterval=capture.actualSampleInterval;
                record.firstTimes.assign(raw[k]->size(),0);record.traces.resize(raw[k]->size());
                for(std::size_t channel=0;channel<raw[k]->size();++channel) {
                    const auto& trace=(*raw[k])[channel];auto& copy=record.traces[channel];
                    if(capture.capturedSamples>int(trace.size())) throw std::runtime_error("Captured samples exceed the receiver buffer.");
                    if(copy.size()>std::size_t(capture.capturedSamples)) copy.clear();
                    copy.insert(copy.end(),trace.begin()+copy.size(),trace.begin()+capture.capturedSamples);
                }
            }
            if(publishedCaptureSamples2D==0) viewer.fitRequest=true;
            publishedCaptureSamples2D=capture.capturedSamples;++viewer.captureRevision;
        }
    }
    const auto& live=liveMonitor2D;
    if(live.count&&publishedLiveRevision2D!=live.revision) {
        const int first=(live.next-live.count+LiveMonitor2D::capacity)%LiveMonitor2D::capacity;
        for(int k=0;k<2;++k) {
            auto& record=viewer.liveRecords[k];record.name=k==0?"Live receivers / Vz":"Live receivers / Vx";
            record.units="m/s";record.sampleTimes.resize(live.count);record.traces.resize(live.channels);
            for(auto& trace:record.traces) trace.resize(live.count);
            const auto& values=k==0?live.vz:live.vx;
            for(int sample=0;sample<live.count;++sample) {
                const int row=(first+sample)%LiveMonitor2D::capacity;record.sampleTimes[sample]=live.times[row];
                for(int channel=0;channel<live.channels;++channel) record.traces[channel][sample]=values[std::size_t(row)*live.channels+channel];
            }
            record.firstTimes.assign(live.channels,record.sampleTimes.front());
            record.sampleInterval=live.count>1?(record.sampleTimes.back()-record.sampleTimes.front())/(live.count-1):stepsPerFrame2D*simulationContext2D.dt;
        }
        if(!publishedLiveRevision2D) viewer.fitRequest=true;
        publishedLiveRevision2D=live.revision;++viewer.liveRevision;
    }
    if(before!=displayedRecordSource2D(viewer)) viewer.fitRequest=true;
}

// Initializes and advances one single-shot simulation using the current setup.
inline void triggerSingleShot(GLHandles& gl, SimState& state) {
    multiSourceMode2D=false;
    acquisition2D.isRecording=false;
    acquisition2D.captureStartStep=0;

    simulationContext2D.src_z_idx = editSrcZ2D;
    simulationContext2D.src_idx = editSrcZ2D * simulationContext2D.NX + editSrcX2D;
    simulationContext2D.src_angle = editAngle2D;
    simulationContext2D.src_type = editSourceType2D;
    simulationContext2D.src_amp = editAmp2D;

    generateRickerWavelet(simulationContext2D.wavelet, simulationContext2D.nt, simulationContext2D.dt, sourceFrequency2D, sourceDelay2D);

    currentIt2D = 0;
    state.running = true;
    elapsedRunWallTime2D = 0.0f;
    activeSources2D.clear();

    releaseGpuSimulation(gpuData2D);
    initializeExternalSimulation2D(gpuData2D, simulationContext2D);

    syncReceiversToGpu();
    // Freeze shot geometry at emission, independently from editable controls used for the next shot.
    if(acquisition2D.capturedSamples==0) {
        acquisition2D.capturedSourceX=editSrcX2D;acquisition2D.capturedSourceZ=
            simulationContext2D.flag_type==3&&simulationContext2D.upFlag?std::max(editSrcZ2D,1):editSrcZ2D;
        acquisition2D.capturedGridSpacing=simulationContext2D.h;acquisition2D.capturedReceivers=acquisition2D.receivers;
        auto& frozen=acquisition2D.frozenModel;
        frozen.sourceX=editSrcX2D;frozen.sourceZ=acquisition2D.capturedSourceZ;frozen.sourceType=editSourceType2D;
        frozen.sourceAmplitude=editAmp2D;frozen.sourceAngle=editAngle2D;frozen.frequency=sourceFrequency2D;
        frozen.delay=sourceDelay2D;frozen.captureStartStep=0;frozen.wavelet=simulationContext2D.wavelet;
    }

    std::fill(simulationContext2D.record_vx.begin(), simulationContext2D.record_vx.end(), 0.0f);
    std::fill(simulationContext2D.record_vz.begin(), simulationContext2D.record_vz.end(), 0.0f);
}

// Export only valid raw samples with frozen physical inputs and millimetre coordinate precision.
inline void exportCapturePackage2D(bool notify=true) {
    const auto& recorder=acquisition2D;
    if(activeExportDirectory2D.empty()) beginExportSession2D(false);
    if(recorder.capturedSamples<1||recorder.capturedReceivers.size()!=recorder.recorded_vz.size())
        throw std::invalid_argument("No valid captured samples or matching frozen receiver geometry.");
    std::vector<SeismicIO::TraceMetadata> geometry(recorder.capturedReceivers.size());
    const auto coordinate=[&](int grid) {
        const double millimetres=double(grid)*recorder.capturedGridSpacing*1000;
        if(!std::isfinite(millimetres)||std::abs(millimetres)>std::numeric_limits<int32_t>::max())
            throw std::invalid_argument("Shot coordinate exceeds SEG-Y millimetre range.");
        return int32_t(std::llround(millimetres));
    };
    for(std::size_t i=0;i<geometry.size();++i) {
        auto& g=geometry[i];g.fieldRecordNum=recorder.currentFileIndex;g.traceInRecord=int(i)+1;g.coordinateScalar=-1000;
        g.sourceX=coordinate(recorder.capturedSourceX);g.sourceY=coordinate(recorder.capturedSourceZ);
        g.groupX=coordinate(recorder.capturedReceivers[i].x);g.groupY=coordinate(recorder.capturedReceivers[i].y);
    }
    ShotExportRequest2D request;request.directory=activeExportDirectory2D;request.prefix=exportPrefix2D;
    request.shot=recorder.currentFileIndex;request.samples=recorder.capturedSamples;request.sampleInterval=recorder.actualSampleInterval;
    request.version=AppUi::productVersion;request.device=exportDevice2D;request.includeCsv=exportCsv2D;request.includeModel=exportModel2D;
    lastExportDirectory2D=exportShotPackage2D(request,recorder.frozenModel,
        capturedTraceCopy2D(recorder.recorded_vx,recorder.capturedSamples),
        capturedTraceCopy2D(recorder.recorded_vz,recorder.capturedSamples),geometry);
    if(notify) {popupMessage2D="Shot package saved: "+pathToUtf8(lastExportDirectory2D);showSuccessPopup2D=true;}
}
