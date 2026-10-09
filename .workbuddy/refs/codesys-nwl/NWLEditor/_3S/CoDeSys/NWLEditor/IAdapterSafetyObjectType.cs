namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterSafetyObjectType
{
	bool IsSafetyBasicPOUObject { get; }

	bool IsSafetyExtendedPOUObject { get; }

	bool IsSafetyExternalPOUObject { get; }
}
