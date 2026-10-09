namespace _3S.CoDeSys.NWLEditor;

internal interface IModificationCell
{
	bool Added { get; set; }

	bool Deleted { get; set; }

	bool Changed { get; set; }

	bool Accepted { get; set; }

	bool DeletedAfter { get; set; }

	bool DeletedBefore { get; set; }

	bool Inserted { get; set; }
}
