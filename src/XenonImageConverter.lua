XenonImageConverter = {}

function XenonImageConverter:include(includes)
	if includes:handle(self:name()) then
		includedirs {
			path.join(ProjectFolder(), "XenonImageConverter")
		}
	end
end

function XenonImageConverter:link(links)
    
end

function XenonImageConverter:use()
    dependson(self:name())
end

function XenonImageConverter:name()
	return "XenonImageConverter"
end

function XenonImageConverter:project()
	local folder = ProjectFolder()
	local includes = Includes:create()
	local links = Links:create()

	project(self:name())
        targetdir(TargetDirectoryBin)
		location "%{wks.location}/src/%{prj.name}"
		kind "ConsoleApp"
		language "C++"
		
		files {
			path.join(folder, "XenonImageConverter/**.h"), 
			path.join(folder, "XenonImageConverter/**.cpp") 
		}
		
		self:include(includes)
		Utils:include(includes)
		ObjImage:include(includes)
		stb:include(includes)

		links:linkto(Utils)
		links:linkto(ObjImage)
		links:linkto(stb)
		links:linkall()

		-- The converter is dropped files on directly: link the compiler runtime into it.
		filter "toolset:gcc or toolset:clang"
			linkoptions { "-static" }
		filter {}
end
