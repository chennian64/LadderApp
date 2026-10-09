using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.SFCObject;

internal abstract class Strings
{
	public static string GetString(string id)
	{
		return ((IEngine)APEnvironment.Engine).ResourceManager.GetString(typeof(Strings), id);
	}

	public static Icon GetIcon(string id)
	{
		return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Strings), "_3S.CoDeSys.SFCObject.Resources." + id);
	}
}
