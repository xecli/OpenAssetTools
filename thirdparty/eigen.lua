eigen = {}

function eigen:include(includes)
	if includes:handle(self:name()) then
		local eigenFolder = path.join(ThirdPartyFolder(), "eigen", "Eigen")

		filter { "toolset:not gcc", "toolset:not clang" }
			includedirs { eigenFolder }

		-- The Eigen headers include files named like standard headers (e.g. Version).
		-- Search the folder after the system directories so that <version> still finds the standard library one.
		filter "toolset:gcc or toolset:clang"
			buildoptions { "-idirafter " .. path.getabsolute(eigenFolder) }
		filter {}
	end
end

function eigen:link()
end

function eigen:use()
	
end

function eigen:name()
    return "eigen"
end

function eigen:project()
end
