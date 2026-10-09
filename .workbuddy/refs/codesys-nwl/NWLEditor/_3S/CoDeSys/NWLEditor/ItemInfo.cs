using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.NWLEditor;

internal class ItemInfo
{
	internal readonly string Info;

	internal readonly IType Type;

	internal ItemInfo(string stInfo, IType stType)
	{
		Info = stInfo;
		Type = stType;
	}
}
