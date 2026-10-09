using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class Strings
{
	public static string GetString(string id)
	{
		return APEnvironment.Engine.ResourceManager.GetString(typeof(Strings), id);
	}

	public static Icon GetIcon(string id)
	{
		return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Strings), "_3S.CoDeSys.SFCEditor.Resources." + id);
	}
}
