package hxcpp;

#if macro
import haxe.Json;
import haxe.io.Path;
import haxe.macro.Compiler;
import haxe.macro.Context;
import sys.io.File;
#end

class Version {
	#if macro
	/**
		Defines libhxcpp and hxcpp as the version in the haxelib.json of the copy
		Haxe loaded this from, so the build tool can tell when another copy builds
		the code. It is `6.0.0` if that file cannot be read.
	**/
	public static function define():Void {
		var version = "6.0.0";
		try {
			var root = Path.directory(Path.directory(Context.resolvePath("hxcpp/Version.hx")));
			var json:{version:String} = Json.parse(File.getContent(Path.join([root, "haxelib.json"])));
			if (json.version != null && json.version != "")
				version = json.version;
		} catch (e:Dynamic) {}
		Compiler.define("libhxcpp", version);
		Compiler.define("hxcpp", version);
	}
	#end
}
