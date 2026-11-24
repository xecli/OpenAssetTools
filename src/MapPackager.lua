MapPackager = {}

function MapPackager:include(includes)
	if includes:handle(self:name()) then
		includedirs {
			path.join(ProjectFolder(), "MapPackager")
		}
	end
end

function MapPackager:link(links)
    
end

function MapPackager:use()
    dependson(self:name())
end

function MapPackager:name()
	return "MapPackager"
end

function MapPackager:project()
	local folder = ProjectFolder()
	local includes = Includes:create()
	local links = Links:create()

	project(self:name())
        targetdir(TargetDirectoryBin)
		location "%{wks.location}/src/%{prj.name}"
		kind "ConsoleApp"
		language "C++"
		
		files {
			path.join(folder, "MapPackager/**.h"), 
			path.join(folder, "MapPackager/**.cpp") 
		}
		
		self:include(includes)
		Utils:include(includes)
		Linking:include(includes)
		ZoneLoading:include(includes)
		ObjImage:include(includes)
		stb:include(includes)
		json:include(includes)

		Raw:use()

		links:linkto(Utils)
		links:linkto(Linking)
		links:linkto(ObjImage)
		links:linkto(stb)
		links:linkall()

		-- Map folders are dropped on the packager directly: link the compiler runtime into it.
		filter "toolset:gcc or toolset:clang"
			linkoptions { "-static" }
		filter {}
end
