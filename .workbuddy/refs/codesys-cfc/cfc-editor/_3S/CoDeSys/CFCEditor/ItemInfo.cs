using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

internal class ItemInfo
{
	internal readonly string LocalInstancePath;

	internal readonly string Info;

	internal readonly IType Type;

	internal readonly string Namespace;

	internal readonly bool QualifiedOnly;

	internal ItemInfo(string stLocalInstancePath, string stInfo, IType stType, string stNamespace, bool bQualifiedOnly)
	{
		LocalInstancePath = stLocalInstancePath;
		Info = stInfo;
		Type = stType;
		Namespace = stNamespace;
		QualifiedOnly = bQualifiedOnly;
	}
}
