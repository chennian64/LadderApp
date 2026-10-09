namespace _3S.CoDeSys.SFCObject;

public abstract class BuildOptionsProvider
{
	public abstract string LibTitle { get; set; }

	public abstract string LibCompany { get; set; }

	public abstract string LibVersion { get; set; }

	public abstract string LibNamespace { get; set; }

	public abstract bool CalcActiveTransOnly { get; set; }
}
