#include "stdafx.h"
#include "ArtistPreview.h"
#include "Utility/dds.h"
#include "Utility/stb_image.h"
#include "tiny_obj_loader.h"
#define TINYGLTF_NO_STB_IMAGE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include "tiny_gltf.h"

// Browse geometry without running a scene, decoding embedded textures or creating
// a render path for each file. A same-name PNG takes precedence in the browser.
wi::Resource ModelThumbnail(const std::string& path)
{
	std::vector<XMFLOAT3> points;
	auto extension = wi::helper::toUpper(wi::helper::GetExtensionFromFileName(path));
	if (extension=="OBJ")
	{
		std::ifstream stream(path);
		tinyobj::attrib_t vertices;
		std::vector<tinyobj::shape_t> shapes;
		std::vector<tinyobj::material_t> materials;
		std::string error;
		if (!tinyobj::LoadObj(&vertices,&shapes,&materials,&error,&stream))
			return {};
		const auto& data=vertices.vertices;
		for (size_t i=0;i+2<data.size();i+=3)
			points.emplace_back(data[i],data[i+1],data[i+2]);
	}
	else if (extension=="GLB" || extension=="VRM" || extension=="GLTF")
	{
		tinygltf::TinyGLTF loader;
		tinygltf::Model model;
		std::string error, warning;
		loader.SetImageLoader([](tinygltf::Image*,int,std::string*,std::string*,int,int,const unsigned char*,int,void*){return true;},nullptr);
		bool ok=extension=="GLTF" ? loader.LoadASCIIFromFile(&model,&error,&warning,path)
			: loader.LoadBinaryFromFile(&model,&error,&warning,path);
		if (!ok) return {};
		for (auto& mesh:model.meshes)
		for (auto& part:mesh.primitives)
		{
			auto it=part.attributes.find("POSITION");
			if (it==part.attributes.end() || size_t(it->second)>=model.accessors.size())
				continue;
			auto& a=model.accessors[it->second];
			if (size_t(a.bufferView)>=model.bufferViews.size() || a.componentType!=TINYGLTF_COMPONENT_TYPE_FLOAT || a.type!=TINYGLTF_TYPE_VEC3)
				continue;
			auto& view=model.bufferViews[a.bufferView];
			if (size_t(view.buffer)>=model.buffers.size()) continue;
			auto& data=model.buffers[view.buffer].data;
			int stride=a.ByteStride(view);
			if (stride<12 || view.byteOffset>data.size() || a.byteOffset>data.size()-view.byteOffset)
				continue;
			size_t offset=view.byteOffset+a.byteOffset;
			for (size_t i=0;i<a.count && offset<=data.size() && data.size()-offset>=12 && points.size()<200000;i++,offset+=stride)
			{
				XMFLOAT3 point;
				std::memcpy(&point,data.data()+offset,12);
				points.push_back(point);
			}
		}
	}
	if (points.empty()) return {};
	XMMATRIX rotation=XMMatrixRotationY(-0.6f)*XMMatrixRotationX(0.35f);
	wi::primitive::AABB box;
	for (auto& point:points)
	{
		XMStoreFloat3(&point,XMVector3Transform(XMLoadFloat3(&point),rotation));
		if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) return {};
		box=wi::primitive::AABB::Merge(box,wi::primitive::AABB(point,point));
	}
	auto center=box.getCenter(),extent=box.getHalfWidth();
	float scale=55/std::max(extent.x,extent.y);
	if (!std::isfinite(scale) || !std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z)) return {};
	std::vector<wi::Color> pixels(128*128,wi::Color(27,39,55,255));
	for (auto& p:points)
	{
		int x=int(64+(p.x-center.x)*scale);
		int y=int(64-(p.y-center.y)*scale);
		if (x<2 || y<2 || x>125 || y>125) continue;
		auto light=uint8_t(160-80*(p.z-center.z)/std::max(extent.z,0.001f));
		for (int v=y-1;v<=y+1;v++)
		for (int u=x-1;u<=x+1;u++)
			if (pixels[u+v*128].getG()<light)
				pixels[u+v*128]=wi::Color(uint8_t(light*0.6f),light,light+12,255);
	}
	wi::graphics::Texture texture;
	wi::Resource result;
	if (wi::texturehelper::CreateTexture(texture,pixels.data(),128,128))
		result.SetTexture(texture);
	return result;
}

// Decode from a single bounded snapshot. Keep the original out of the scene
// resource cache and leave GPU uploads to the browser's update thread.
std::vector<uint8_t> DecodePreview(const std::string& path)
{
	constexpr size_t maxBytes = 32 * 1024 * 1024;
	std::vector<uint8_t> bytes;
	if (!wi::helper::FileRead(path, bytes, maxBytes+1) || bytes.empty() || bytes.size()>maxBytes)
		return {};
	int width, height, channels;
	const int size = int(bytes.size());
	if (!stbi_info_from_memory(bytes.data(), size, &width, &height, &channels) ||
		width <= 0 || height <= 0 || int64_t(width)*height > 4096*4096)
		return {};
	// HDR decoding creates an intermediate float buffer before conversion.
	if (int64_t(width)*height > 4096*2048 && stbi_is_hdr_from_memory(bytes.data(), size))
		return {};
	auto pixels = stbi_load_from_memory(bytes.data(), size, &width, &height, &channels, 4);
	if (!pixels)
		return {};
	std::vector<uint8_t> result(PreviewSize*PreviewSize*4);
	for (int y=0; y<PreviewSize; ++y)
	{
		int sy = (2*y+1)*height/(2*PreviewSize);
		for (int x=0; x<PreviewSize; ++x)
		{
			int sx = (2*x+1)*width/(2*PreviewSize);
			std::memcpy(result.data()+4*(y*PreviewSize+x), pixels+4*(sy*width+sx), 4);
		}
	}
	stbi_image_free(pixels);
	return result;
}

// Read one mip of the first face directly. Browsing must not start streaming
// the full material or sky resource, or change its scene cache entry.
wi::Resource DDSPreview(const std::string& path)
{
	using namespace wi::graphics;
	std::ifstream file(path, std::ios::binary);
	dds::Header header = {};
	file.read(reinterpret_cast<char*>(&header), sizeof(header));
	const auto h = dds::read_header(&header, file.gcount());
	if (!h.is_valid() || !h.array_size() || h.depth() != 1 || h.mip_levels() > 16 ||
		h.width() > 32768 || h.height() > 32768 || !h.header.dwWidth || !h.header.dwHeight)
		return {};

	TextureDesc desc;
	switch (h.format())
	{
	case dds::DXGI_FORMAT_R8_UNORM: desc.format = Format::R8_UNORM; break;
	case dds::DXGI_FORMAT_R8G8_UNORM: desc.format = Format::R8G8_UNORM; break;
	case dds::DXGI_FORMAT_R8G8B8A8_UNORM: desc.format = Format::R8G8B8A8_UNORM; break;
	case dds::DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: desc.format = Format::R8G8B8A8_UNORM_SRGB; break;
	case dds::DXGI_FORMAT_B8G8R8A8_UNORM: desc.format = Format::B8G8R8A8_UNORM; break;
	case dds::DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: desc.format = Format::B8G8R8A8_UNORM_SRGB; break;
	case dds::DXGI_FORMAT_R16G16B16A16_FLOAT: desc.format = Format::R16G16B16A16_FLOAT; break;
	case dds::DXGI_FORMAT_BC1_UNORM: desc.format = Format::BC1_UNORM; break;
	case dds::DXGI_FORMAT_BC1_UNORM_SRGB: desc.format = Format::BC1_UNORM_SRGB; break;
	case dds::DXGI_FORMAT_BC2_UNORM: desc.format = Format::BC2_UNORM; break;
	case dds::DXGI_FORMAT_BC2_UNORM_SRGB: desc.format = Format::BC2_UNORM_SRGB; break;
	case dds::DXGI_FORMAT_BC3_UNORM: desc.format = Format::BC3_UNORM; break;
	case dds::DXGI_FORMAT_BC3_UNORM_SRGB: desc.format = Format::BC3_UNORM_SRGB; break;
	case dds::DXGI_FORMAT_BC4_UNORM: desc.format = Format::BC4_UNORM; break;
	case dds::DXGI_FORMAT_BC5_UNORM: desc.format = Format::BC5_UNORM; break;
	case dds::DXGI_FORMAT_BC6H_UF16: desc.format = Format::BC6H_UF16; break;
	case dds::DXGI_FORMAT_BC6H_SF16: desc.format = Format::BC6H_SF16; break;
	case dds::DXGI_FORMAT_BC7_UNORM: desc.format = Format::BC7_UNORM; break;
	case dds::DXGI_FORMAT_BC7_UNORM_SRGB: desc.format = Format::BC7_UNORM_SRGB; break;

	default: return {};
	}
	unsigned mip = 0;
	while (mip + 1 < h.mip_levels() && (std::max(h.width(), h.height()) >> mip) > PreviewSize)
		++mip;
	const auto size = h.mip_size(mip);
	if (!size || size > 512 * 1024)
		return {};
	std::vector<uint8_t> bytes(size);
	file.clear();
	file.seekg(h.mip_offset(mip));
	if (!file.read(reinterpret_cast<char*>(bytes.data()), size))
		return {};

	desc.width = std::max(1u, h.width() >> mip);
	desc.height = std::max(1u, h.height() >> mip);
	desc.bind_flags = BindFlag::SHADER_RESOURCE;
	SubresourceData init = {};
	init.data_ptr = bytes.data();
	init.row_pitch = h.row_pitch(mip);
	init.slice_pitch = h.slice_pitch(mip);
	Texture texture;
	wi::Resource result;
	if (GetDevice()->CreateTexture(&desc, &init, &texture))
		result.SetTexture(texture);
	return result;
}
