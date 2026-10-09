namespace _3S.CoDeSys.SFCEditor;

internal interface IModificationCell
{
	bool Added { get; set; }

	bool Deleted { get; set; }

	bool Changed { get; set; }

	bool Accepted { get; set; }

	bool Embedded { get; set; }
}
