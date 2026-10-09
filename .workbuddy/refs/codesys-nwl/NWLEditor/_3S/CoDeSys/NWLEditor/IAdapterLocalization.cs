using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterLocalization
{
	bool IsLocalizationActive { get; }

	void SetLocalizedObject(IMetaObject obj, bool bLocalizationActive);

	string GetNeutralString(object item, string stLocalizedString);

	string GetNeutralActionName();

	bool IsComment(long nPositionCombined, string stText);
}
