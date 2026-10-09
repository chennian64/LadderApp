using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class Modification : IModification2, IModification
{
	public bool Inserted { get; set; }

	public bool ChangedContents { get; set; }

	public bool Added { get; set; }

	public bool Deleted { get; set; }

	public bool Changed { get; set; }

	public bool Accepted { get; set; }

	public bool DeletedAfter { get; set; }

	public bool DeletedBefore { get; set; }
}
