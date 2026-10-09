using System;
using System.Drawing;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class Ad
{
	public static bool IsSafetyEditor => false;

	public static Type ImplementationObjectType => typeof(INWLImplementationObject);

	public static string DefaultBooleanType => "BOOL";

	public static Icon OptionEditorIcon => Icons.NWLSmall;
}
