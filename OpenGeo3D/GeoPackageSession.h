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

namespace opengeo3d {

	/// @brief GeoPackage读取会话。
	/// 加载工程或独立模型，并维持数据库连接、几何对象工厂与内嵌纹理临时文件（经Reader持有）。
	/// 属性场懒加载依赖数据库连接与对象工厂，故本会话的存续期须覆盖所加载geo3dml对象的使用期。
	class GeoPackageSession {
	public:
		GeoPackageSession();
		virtual ~GeoPackageSession();

		/// @brief 读取GeoPackage文件（工程或独立模型）。
		/// 内嵌纹理由Reader提取至临时目录并改写纹理URI，Actor构建时纹理即生效；本会话维持Reader存续使纹理文件可用。
		/// @return 工程或模型对象，由调用者负责释放。失败返回nullptr，错误信息见Error()。
		geo3dml::Object* Load(const QString& filePath);

		std::string Error() const;

	private:
		std::unique_ptr<g3dvtk::ObjectFactory> factory_;
		std::unique_ptr<g3dsqlite::Reader> reader_;
		std::string error_;
	};
}
