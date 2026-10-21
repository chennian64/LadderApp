using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class FileLimitRootDiffNode : TitledDiffNode, IDiffGenericNodeWithReplacableChildren, IAcceptSingleChecker, IDiffGenericNodeWithProvider
{
	private IFileLimit _fileLimit;

	private IDiffGenericContentProviderBase _provider;

	public IDiffGenericContentProviderBase Provider => _provider;

	internal FileLimitRootDiffNode(IDiffGenericContentProviderBase provider, IFileLimit fileLimit)
		: base(Strings.CompareLimit_Text, null)
	{
		_fileLimit = fileLimit;
		_provider = provider;
	}

	public void AssignChildReplacements(IObject modifiableObject, IEnumerable<IDiffGenericChildReplacement> replacements)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		IEnumerator<IDiffGenericChildReplacement> enumerator = replacements.GetEnumerator();
		enumerator.MoveNext();
		if (!(((IDiffGenericChildReplacement)((IEnumerator)enumerator).Current).Replacement is FileLimitRootDiffNode fileLimitRootDiffNode))
		{
			return;
		}
		IDiffGenericContentProviderBase provider = _provider;
		IDiffGenericSnippetProvider val = (IDiffGenericSnippetProvider)(object)((provider is IDiffGenericSnippetProvider) ? provider : null);
		if (val != null)
		{
			IDiffGenericContentProviderBase parent = val.Parent;
			IFileLimitDiffGenericContentProvider val2 = (IFileLimitDiffGenericContentProvider)(object)((parent is IFileLimitDiffGenericContentProvider) ? parent : null);
			if (val2 != null)
			{
				val2.SetFileLimit(modifiableObject, fileLimitRootDiffNode._fileLimit);
			}
		}
	}

	public bool CanAcceptSingle(IDiffGenericViewer viewer, IDiffGenericNode nodeLeft, IDiffGenericNode nodeRight)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		FileLimitRootDiffNode fileLimitRootDiffNode = NodeUtilities.GetAcceptSingleCheckerParent(nodeLeft, viewer, bLeftNode: true) as FileLimitRootDiffNode;
		FileLimitRootDiffNode fileLimitRootDiffNode2 = NodeUtilities.GetAcceptSingleCheckerParent(nodeRight, viewer, bLeftNode: false) as FileLimitRootDiffNode;
		if (fileLimitRootDiffNode != null && fileLimitRootDiffNode2 != null)
		{
			FileLimit type = fileLimitRootDiffNode._fileLimit.Type;
			return ((object)(FileLimit)(ref type)).Equals((object)fileLimitRootDiffNode2._fileLimit.Type);
		}
		return false;
	}
}
