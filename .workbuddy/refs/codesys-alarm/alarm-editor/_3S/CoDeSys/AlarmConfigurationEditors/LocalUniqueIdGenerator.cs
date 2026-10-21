using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors;

internal sealed class LocalUniqueIdGenerator : DefaultUniqueIdGenerator, IUniqueIdGenerator
{
	void IUniqueIdGenerator.Reset()
	{
		Reset();
	}

	long IUniqueIdGenerator.GetNext(bool bMarkAsUsed)
	{
		return GetNext(bMarkAsUsed);
	}

	void IUniqueIdGenerator.Use(long nId)
	{
		Use(nId);
	}

	bool IUniqueIdGenerator.IsUsed(long nId)
	{
		return IsUsed(nId);
	}

	void IUniqueIdGenerator.RestoreFromString(string st)
	{
		RestoreFromString(st);
	}

	string IUniqueIdGenerator.StoreToString()
	{
		return StoreToString();
	}
}
