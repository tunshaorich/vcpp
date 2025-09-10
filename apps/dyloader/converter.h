// Copyright (c) 2024, Tencent Inc.
// All rights reserved.

#pragma once

#include <memory>
#include <ostream>
#include <string>

#if defined(_WIN32) || defined(__CYGWIN__)
// Windows 平台处理（MSVC 或 MinGW）
#  ifdef LIBCONVERTER_EXPORT
#    define LIBCONVERTER_API __declspec(dllexport)
#  else
#    define LIBCONVERTER_API __declspec(dllimport)
#  endif
#else
#  if __GNUC__ >= 4 || defined(__clang__)
// 非 Windows 平台（Linux/macOS）
// GCC ≥4.0 或 Clang 编译器，使用 visibility 属性
#    ifdef LIBCONVERTER_EXPORT
#      define LIBCONVERTER_API __attribute__((visibility("default")))
#    else
#      define LIBCONVERTER_API
#    endif
#  else
#    define LIBCONVERTER_API
#  endif
#endif

namespace tencent {
namespace docs {
namespace converter {

class OOXMLConverter;
class OOXMLConverterListener;

#ifdef DOCS_CONVERTER_WASM
#  undef DOCS_RAW_POINTER  // WASM不能用裸指针进行导出
#  define DOCS_RAW_STRING  // 使用原生std::string作为参数
#endif

#if defined(DOCS_RAW_POINTER)
using OOXMLConverterPtr = OOXMLConverter*;
using OOXMLConverterListenerPtr = OOXMLConverterListener*;
#else
using OOXMLConverterPtr = std::shared_ptr<OOXMLConverter>;
using OOXMLConverterListenerPtr = std::shared_ptr<OOXMLConverterListener>;
#endif

#if defined(DOCS_RAW_STRING)
using OOXMLString = std::string;
#else
// 在某些编译条件下，OOXMLString sdk与调用平台可能会有差异，做个差分
class LIBCONVERTER_API OOXMLString {
 public:
  OOXMLString(const char* data, size_t size);
  OOXMLString(const char* data) : OOXMLString(data, std::strlen(data)) {}  // NOLINT(runtime/explicit)
  OOXMLString(const std::string& s);                                       // NOLINT(runtime/explicit)
  ~OOXMLString();

  size_t size() const;
  bool empty() const;
  const char* data() const;
  char* data();
  const char* c_str() const;
  // 转换为 std::string_view
  operator std::string_view() const { return std::string_view(data_, size_); }
  operator std::string() const { return std::string(data_, size_); }
  // 输出流支持
  friend std::ostream& operator<<(std::ostream& os, const OOXMLString& s) { return os.write(s.data_, s.size_); }

 private:
  char* data_ = nullptr;
  size_t size_ = 0;
};
#endif

class LIBCONVERTER_API OOXMLConverterListener {
 public:
  virtual ~OOXMLConverterListener() = default;

  virtual void OnNotifyChunkData(const OOXMLString& chunkdata) {}
  virtual void OnNotifySaveResult(const OOXMLString& response) {}
  virtual void OnNotifyApplyResult(const OOXMLString& taskid, int errcode, const OOXMLString& message) {}

  // 导入生命周期控制
  virtual void OnNotifyImportStart() {}
  virtual void OnNotifyImportEnd() {}
};

enum class DocsConverterType : int {
  kUnknown = 0,
  kDocument,
  kSpreadsheet,
  kPresentation,
};

// ooxml converter 创建生成的品类数据处理对象
class LIBCONVERTER_API DocsConverter {
 public:
  DocsConverter() = default;
  virtual ~DocsConverter() = default;

  DocsConverterType type() const { return type_; }

  virtual int Apply(const OOXMLString& request) = 0;

  virtual int Open(const OOXMLString& opts) = 0;
  virtual int Save(const OOXMLString& opts) = 0;

  // 取消导入/ 目前不支持导出流程
  virtual void Cancel() = 0;

  virtual int SaveKeyframe(const OOXMLString& opts) = 0;

 protected:
  DocsConverterType type_ = DocsConverterType::kUnknown;
};

class LIBCONVERTER_API SpreadsheetConverter : public DocsConverter {
 public:
  SpreadsheetConverter() { type_ = DocsConverterType::kSpreadsheet; }
  ~SpreadsheetConverter() override = default;

  virtual OOXMLString GetWorkbookData(const OOXMLString& request) = 0;

  virtual OOXMLString GetSheetData(const OOXMLString& request) = 0;

  virtual OOXMLString WrapperCalculate(OOXMLString request_str, const OOXMLString& cache_key) = 0;

  virtual OOXMLString WrapperGetFormulaResult(OOXMLString request_str, const OOXMLString& cache_key) = 0;

  virtual OOXMLString WrapperGetSheetsInfo() = 0;

  virtual void WrapperClearAllCalculateEngineCache() = 0;

  virtual void WrapperClearCalculateEngineCache(const OOXMLString& cache_key) = 0;

  // 下面是单元格修订记录的
  virtual OOXMLString WrapperCellHistoryFilterAndRecordChangeSets(OOXMLString request_str) = 0;

  virtual OOXMLString WrapperCellHistoryConstructResult(OOXMLString request_str) = 0;

  virtual void WrapperCellHistoryClearCache() = 0;
};

class LIBCONVERTER_API PresentationConverter : public DocsConverter {
 public:
  PresentationConverter() { type_ = DocsConverterType::kPresentation; }
  ~PresentationConverter() override = default;
};

class LIBCONVERTER_API OOXMLConverter {
 public:
  virtual ~OOXMLConverter() = default;

  virtual int Open(const OOXMLString& opts) = 0;
  virtual int Save(const OOXMLString& opts) = 0;

  // 删除保存的Document 以优化内存占用
  virtual void ReleaseDocument() = 0;

  virtual int ImgConvert(const OOXMLString& opts) = 0;

  virtual int SaveKeyframe(const OOXMLString& opts) = 0;

  // 取消导入/ 目前不支持导出流程
  virtual void Cancel() = 0;
  // 目前导入完成之后才能编辑
  virtual int Apply(const OOXMLString& request) = 0;
  virtual void SetOOXMLConverterListenner(OOXMLConverterListenerPtr listenner) = 0;
  virtual OOXMLString Version() = 0;

  // converter 接口(优先用)
  // 创建通用的Converter接口对象， 目前doc可以用
  virtual std::shared_ptr<DocsConverter> NewCommonConverter() = 0;
  // 创建 sheet converter接口对象，目前sheet可以用
  virtual std::shared_ptr<SpreadsheetConverter> NewSpreadsheetConverter() = 0;
  virtual std::shared_ptr<PresentationConverter> NewPresentationConverter() = 0;
  // virtual std::shared_ptr<WordprocessingConverter> NewWordprocessingConverter() = 0;

  // （暂时兼容老接口，后续会去掉）兼容OOXMLConverter老接口
  // 使用ooxml converter本身的接口对象， 利用ooxmlconverter.open 打开文件后通过docsconverter获取品类的converter对象
  virtual std::shared_ptr<DocsConverter> Converter() = 0;

 protected:
  OOXMLConverter() = default;
};

LIBCONVERTER_API OOXMLConverterPtr NewOOXMLConverter();
LIBCONVERTER_API OOXMLString Version();

#if defined(_WIN32) || defined(__CYGWIN__)
// windows下字符集需要转为utf8编码,windows有特有的字符集编码
LIBCONVERTER_API OOXMLString WCharToUTF8(const std::wstring&);
#endif

// TODO(rankyxiong): 后续应该是用C++ options来作为参数进行传递
// std::shared_ptr<OOXMLConverter> NewOOXMLConverter(std::shared_ptr<Opts> opts);

}  // namespace converter
}  // namespace docs
}  // namespace tencent
