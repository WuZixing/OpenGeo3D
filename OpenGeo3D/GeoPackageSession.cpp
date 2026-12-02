// UTF-8编码
#include "GeoPackageSession.h"
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <g3dvtk/ObjectFactory.h>
#include <g3dsqlite/Reader.h>
#include <geo3dml/LineSymbolizer.h>
#include <geo3dml/Map.h>
#include <geo3dml/PointSymbolizer.h>
#include <geo3dml/Project.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <map>

using namespace opengeo3d;

namespace {

	const char* const TextureURIPrefix = "gpkg-texture:";
	const size_t TextureURIPrefixLength = 13;

	QString TextureFileExtension(const std::string& contentType) {
		if (contentType == "image/png") {
			return QStringLiteral(".png");
		}
		if (contentType == "image/jpeg") {
			return QStringLiteral(".jpg");
		}
		if (contentType == "image/gif") {
			return QStringLiteral(".gif");
		}
		if (contentType == "image/bmp") {
			return QStringLiteral(".bmp");
		}
		if (contentType == "image/tiff") {
			return QStringLiteral(".tif");
		}
		return QStringLiteral(".dat");
	}

	void RewriteTextureURI(geo3dml::Texture& texture, g3dsqlite::Reader& reader,
		std::unique_ptr<QTemporaryDir>& textureDir, std::map<std::string, std::string>& extractedTextures) {
		const std::string& uri = texture.GetImageURI();
		if (uri.compare(0, TextureURIPrefixLength, TextureURIPrefix) != 0) {
			return;
		}
		std::string textureId = uri.substr(TextureURIPrefixLength);
		auto it = extractedTextures.find(textureId);
		if (it != extractedTextures.end()) {
			texture.SetImageURI(it->second);
			return;
		}
		std::string data, contentType;
		if (!reader.GetTextureData(textureId, data, contentType)) {
			return;
		}
		if (textureDir == nullptr) {
			textureDir.reset(new QTemporaryDir());
			if (!textureDir->isValid()) {
				textureDir.reset();
				return;
			}
		}
		QString filePath = textureDir->filePath(QString::fromUtf8(textureId.c_str()) + TextureFileExtension(contentType));
		QFile textureFile(filePath);
		if (!textureFile.open(QIODevice::WriteOnly)) {
			return;
		}
		textureFile.write(data.data(), static_cast<qint64>(data.size()));
		textureFile.close();
		std::string localPath = filePath.toUtf8().constData();
		extractedTextures[textureId] = localPath;
		texture.SetImageURI(localPath);
	}

	void RewriteMaterialTextures(geo3dml::PBRMaterial& material, g3dsqlite::Reader& reader,
		std::unique_ptr<QTemporaryDir>& textureDir, std::map<std::string, std::string>& extractedTextures) {
		geo3dml::Texture base = material.GetBaseTexture();
		RewriteTextureURI(base, reader, textureDir, extractedTextures);
		material.SetBaseTexture(base);
		geo3dml::Texture normal = material.GetNormalTexture();
		RewriteTextureURI(normal, reader, textureDir, extractedTextures);
		material.SetNormalTexture(normal);
		geo3dml::Texture occlusion = material.GetOcclusionTexture();
		RewriteTextureURI(occlusion, reader, textureDir, extractedTextures);
		material.SetOcclusionTexture(occlusion);
	}

	void RewriteSymbolizerTextures(geo3dml::Symbolizer* symbolizer, g3dsqlite::Reader& reader,
		std::unique_ptr<QTemporaryDir>& textureDir, std::map<std::string, std::string>& extractedTextures) {
		if (symbolizer == nullptr) {
			return;
		}
		if (geo3dml::PointSymbolizer* pointSym = dynamic_cast<geo3dml::PointSymbolizer*>(symbolizer)) {
			geo3dml::PBRMaterial material = pointSym->GetMaterial();
			RewriteMaterialTextures(material, reader, textureDir, extractedTextures);
			pointSym->SetMaterial(material);
		} else if (geo3dml::LineSymbolizer* lineSym = dynamic_cast<geo3dml::LineSymbolizer*>(symbolizer)) {
			geo3dml::PBRMaterial material = lineSym->GetMaterial();
			RewriteMaterialTextures(material, reader, textureDir, extractedTextures);
			lineSym->SetMaterial(material);
		} else if (geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(symbolizer)) {
			geo3dml::PBRMaterial front = surfaceSym->GetFrontMaterial();
			RewriteMaterialTextures(front, reader, textureDir, extractedTextures);
			surfaceSym->SetFrontMaterial(front);
			if (surfaceSym->IsBackRenderEnabled()) {
				geo3dml::PBRMaterial back = surfaceSym->GetBackMaterial();
				RewriteMaterialTextures(back, reader, textureDir, extractedTextures);
				surfaceSym->SetBackMaterial(back);
			}
			if (surfaceSym->IsVertexRenderEnabled()) {
				RewriteSymbolizerTextures(surfaceSym->GetVertexSymbolizer(), reader, textureDir, extractedTextures);
			}
			if (surfaceSym->IsFrameRenderEnabled()) {
				RewriteSymbolizerTextures(surfaceSym->GetFrameSymbolizer(), reader, textureDir, extractedTextures);
			}
		}
	}

	void RewriteStyleTextures(geo3dml::Style* style, g3dsqlite::Reader& reader,
		std::unique_ptr<QTemporaryDir>& textureDir, std::map<std::string, std::string>& extractedTextures) {
		int ruleCount = style->GetRuleCount();
		for (int r = 0; r < ruleCount; ++r) {
			RewriteSymbolizerTextures(style->GetRuleAt(r)->GetSymbolizer(), reader, textureDir, extractedTextures);
		}
	}

}

GeoPackageSession::GeoPackageSession() : factory_(new g3dvtk::ObjectFactory()) {
}

GeoPackageSession::~GeoPackageSession() {
}

geo3dml::Object* GeoPackageSession::Load(const QString& filePath) {
	error_.clear();
	reader_.reset(new g3dsqlite::Reader(factory_.get()));
	geo3dml::Object* object = reader_->LoadFile(filePath.toUtf8().constData());
	if (object == nullptr) {
		error_ = reader_->Error();
		reader_.reset();
		return nullptr;
	}
	ExtractEmbeddedTextures(object);
	return object;
}

std::string GeoPackageSession::Error() const {
	return error_;
}

bool GeoPackageSession::ExtractEmbeddedTextures(geo3dml::Object* object) {
	geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(object);
	if (project == nullptr) {
		return false;
	}
	std::map<std::string, std::string> extractedTextures;
	int mapCount = project->GetMapCount();
	for (int m = 0; m < mapCount; ++m) {
		geo3dml::Map* map = project->GetMapAt(m);
		int layerCount = map->GetLayerCount();
		for (int l = 0; l < layerCount; ++l) {
			geo3dml::Layer* layer = map->GetLayerAt(l);
			int styleCount = layer->GetStyleCount();
			for (int s = 0; s < styleCount; ++s) {
				RewriteStyleTextures(layer->GetStyleAt(s), *reader_, textureDir_, extractedTextures);
			}
		}
	}
	if (extractedTextures.empty()) {
		return false;
	}
	for (int m = 0; m < mapCount; ++m) {
		geo3dml::Map* map = project->GetMapAt(m);
		int layerCount = map->GetLayerCount();
		for (int l = 0; l < layerCount; ++l) {
			geo3dml::Layer* layer = map->GetLayerAt(l);
			if (layer->GetStyleCount() > 0) {
				layer->RebuildActorsFromFeaturesByStyle(0, factory_.get());
			}
		}
	}
	return true;
}