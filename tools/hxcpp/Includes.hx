import haxe.io.Path;
import sys.FileSystem;
using StringTools;

// Finds the headers that sources include, and those that they include in turn, so that a change to one
//  rebuilds what uses it. A header is looked for next to the file that includes it, then in the include
//  directories of the group; those of the system are not found, and not needed.
// Conditions are not evaluated, so a header counts when any configuration includes it.
class Includes
{
   // What each file includes, as written: names start with their quote or bracket, and those of macros
   //  with an equals sign, as FreeType has. Macros that name a header are "=NAME" and then it
   static var mWritten = new Map<String, Array<String>>();
   static var mExists = new Map<String, Bool>();

   var mDirs:Array<String>;
   // What each file includes, as paths
   var mFound:Map<String, Array<String>>;

   public function new(inFlags:Array<String>)
   {
      mDirs = [];
      mFound = new Map<String, Array<String>>();
      for(i in 0...inFlags.length)
      {
         var flag = inFlags[i];
         var dir = (flag=="-I" || flag=="-isystem" || flag=="-iquote") ? inFlags[i+1] :
                   flag.startsWith("-I") ? flag.substr(2) : null;
         if (dir!=null && FileSystem.exists(dir))
            mDirs.push(Path.addTrailingSlash(dir));
      }
   }

   // Every header that inFile needs, without inFile
   public function getAll(inFile:String):Array<String>
   {
      var result = new Array<String>();
      var seen = new Map<String, Bool>();
      seen.set(inFile, true);
      var todo = [inFile];
      // One can be defined again to name another header
      var macros = new Map<String, Array<String>>();
      var wanted = new Array<String>();
      while(todo.length>0)
      {
         for(header in getDirect(todo.pop()))
         {
            if (header.fastCodeAt(0)=="=".code)
            {
               var parts = header.split("\n");
               if (parts.length==1)
               {
                  wanted.push(header);
                  continue;
               }
               if (!macros.exists(parts[0]))
                  macros.set(parts[0], []);
               macros.get(parts[0]).push(parts[1]);
               continue;
            }
            if (!seen.exists(header))
            {
               seen.set(header, true);
               result.push(header);
               todo.push(header);
            }
         }
         if (todo.length==0)
         {
            for(name in wanted)
            {
               var headers = macros.get(name);
               if (headers!=null)
                  for(header in headers)
                     if (!seen.exists(header))
                     {
                        seen.set(header, true);
                        result.push(header);
                        todo.push(header);
                     }
            }
         }
      }
      return result;
   }

   function getDirect(inFile:String):Array<String>
   {
      var result = mFound.get(inFile);
      if (result==null)
      {
         result = [];
         var here = Path.directory(inFile);
         here = here=="" ? "" : here + "/";
         for(entry in getWritten(inFile))
         {
            var macroName = "";
            var written = entry;
            if (entry.fastCodeAt(0)=="=".code)
            {
               var split = entry.indexOf("\n");
               if (split<0)
               {
                  result.push(entry);
                  continue;
               }
               macroName = entry.substr(0, split+1);
               written = entry.substr(split+1);
            }
            var name = written.substr(1);
            var found = written.fastCodeAt(0)=='"'.code && exists(here + name) ? here + name : null;
            var i = 0;
            while(found==null && i<mDirs.length)
            {
               if (exists(mDirs[i] + name))
                  found = mDirs[i] + name;
               i++;
            }
            if (found!=null)
               result.push(macroName + Path.normalize(found));
         }
         mFound.set(inFile, result);
      }
      return result;
   }

   static function exists(inPath:String):Bool
   {
      var result = mExists.get(inPath);
      if (result==null)
      {
         result = FileSystem.exists(inPath) && !FileSystem.isDirectory(inPath);
         mExists.set(inPath, result);
      }
      return result;
   }

   static function getWritten(inFile:String):Array<String>
   {
      var result = mWritten.get(inFile);
      if (result==null)
      {
         result = FileSystem.exists(inFile) ? parse(sys.io.File.getContent(inFile)) : [];
         mWritten.set(inFile, result);
      }
      return result;
   }

   public static function parse(inSource:String):Array<String>
   {
      var result = new Array<String>();
      // Objective-C has import, NASM has %include
      for(word in ["include", "import", "define"])
      {
         var pos = inSource.indexOf(word);
         while(pos>=0)
         {
            var i = skipSpace(inSource, pos-1, -1);
            var mark = i<0 ? 0 : StringTools.fastCodeAt(inSource, i);
            if ((mark=="#".code || mark=="%".code))
            {
               i = skipSpace(inSource, i-1, -1);
               var before = i<0 ? "\n".code : StringTools.fastCodeAt(inSource, i);
               i = pos + word.length;
               if (inSource.substr(i, 5)=="_next")
                  i += 5;
               i = skipSpace(inSource, i, 1);
               var macroName = "";
               var start = i;
               while(i<inSource.length && isName(StringTools.fastCodeAt(inSource, i)))
                  i++;
               if (i>start)
               {
                  macroName = "=" + inSource.substring(start, i);
                  i = skipSpace(inSource, i, 1);
               }
               var open = i<inSource.length ? StringTools.fastCodeAt(inSource, i) : 0;
               if (before=="\n".code || before=="\r".code || before==0xBF)
               {
                  if (macroName!="" && word!="define")
                     result.push(macroName);
                  else if ((macroName!="")==(word=="define") && (open=='"'.code || open=="<".code))
                  {
                     var end = inSource.indexOf(open=="<".code ? ">" : '"', i+1);
                     if (end>i)
                        result.push((macroName=="" ? "" : macroName + "\n") + inSource.substring(i, end));
                  }
               }
            }
            pos = inSource.indexOf(word, pos + word.length);
         }
      }
      return result;
   }

   static function isName(inCode:Int):Bool
   {
      return inCode=="_".code || (inCode>="0".code && inCode<="9".code) || (inCode>="A".code && inCode<="Z".code) ||
         (inCode>="a".code && inCode<="z".code);
   }

   static function skipSpace(inSource:String, inPos:Int, inStep:Int):Int
   {
      while(inPos>=0 && inPos<inSource.length)
      {
         var code = StringTools.fastCodeAt(inSource, inPos);
         if (code!=" ".code && code!="\t".code)
            break;
         inPos += inStep;
      }
      return inPos;
   }
}
