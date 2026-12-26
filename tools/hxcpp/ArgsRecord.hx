import haxe.crypto.Md5;
import haxe.io.Path;
import sys.FileSystem;
import sys.io.File;

// What each object of a group was compiled with, so that other flags compile it again. The compile cache
//  has this in the names of its objects.
class ArgsRecord
{
   var mFile:String;
   var mArgs:Map<String,String>;
   var mChanged:Bool;

   public function new(inFile:String)
   {
      mFile = inFile;
      mArgs = new Map<String,String>();
      mChanged = false;
      if (FileSystem.exists(inFile))
         for(line in File.getContent(inFile).split("\n"))
            if (line.length>33)
               mArgs.set(line.substr(33), line.substr(0,32));
   }

   // Removes an object of other arguments, so that it is still missing if the build stops here
   public function check(inObj:String, inArgs:Array<String>)
   {
      var args = Md5.encode(inArgs.join(" "));
      if (mArgs.get(inObj)!=args)
      {
         if (FileSystem.exists(inObj))
            FileSystem.deleteFile(inObj);
         mArgs.set(inObj, args);
         mChanged = true;
      }
   }

   public function save()
   {
      if (!mChanged)
         return;
      PathManager.mkdir(Path.directory(mFile));
      var lines = [for(obj in mArgs.keys()) mArgs.get(obj) + " " + obj];
      lines.sort(Reflect.compare);
      File.saveContent(mFile, lines.join("\n"));
   }
}
