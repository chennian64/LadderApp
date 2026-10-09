namespace _3S.CoDeSys.SFCObject;

public abstract class FlagsProvider
{
	public abstract int Count { get; }

	public abstract FlagDefinition this[int idx] { get; }

	public abstract bool GetWriteCopy();
}
