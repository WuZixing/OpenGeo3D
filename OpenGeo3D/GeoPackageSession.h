// UTF-8编码
#pragma once

#include <memory>
#include <string>
#include <QtCore/QString>

namespace geo3dml {
	class Object;
}

namespace g3dvtk {
	class ObjectFactory;
}

namespace g3dsqlite {
	class Reader;
}

class QTemporaryDir;

namespace opengeo3d {

	/// @brief GeoPackage读取会话。
	/// 加载工程或独立模型，并维持数据库连接、几何对象工厂与已提取的内嵌纹理文件。
	/// 属性场懒加载依赖数据库连接与对象工厂，故本会话的存续期须覆盖所加载geo3dml对象的使用期。
	class GeoPackageSession {
	public:
		GeoPackageSession();
		virtual ~GeoPackageSession();

		/// @brief 读取GeoPackage文件（工程或独立模型）。
		/// 内嵌纹理提取至临时目录并改写纹理URI，随后重建带样式图层的Actor使纹理生效。
		/// @return 工程或模型对象，由调用者负责释放。失败返回nullptr，错误信息见Error()。
		geo3dml::Object* Load(const QString& filePath);

		std::string Error() const;

	private:
		bool ExtractEmbeddedTextures(geo3dml::Object* object);

	private:
		std::unique_ptr<g3dvtk::ObjectFactory> factory_;
		std::unique_ptr<g3dsqlite::Reader> reader_;
		std::unique_ptr<QTemporaryDir> textureDir_;
		std::string error_;
	};
}