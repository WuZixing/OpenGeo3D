// UTF-8编码
#include "GeoPackageSession.h"
#include <g3dvtk/ObjectFactory.h>
#include <g3dsqlite/Reader.h>

using namespace opengeo3d;

GeoPackageSession::GeoPackageSession() : factory_(new g3dvtk::ObjectFactory()) {
}

GeoPackageSession::~GeoPackageSession() {
}

geo3dml::Object* GeoPackageSession::Load(const QString& filePath) {
	error_.clear();
	reader_.reset(new g3dsqlite::Reader(factory_.get()));
	geo3dml::Object* object = reader_->LoadFile(filePath.toUtf8().constData(), true);
	if (object == nullptr) {
		error_ = reader_->Error();
		reader_.reset();
		return nullptr;
	}
	return object;
}

std::string GeoPackageSession::Error() const {
	return error_;
}
