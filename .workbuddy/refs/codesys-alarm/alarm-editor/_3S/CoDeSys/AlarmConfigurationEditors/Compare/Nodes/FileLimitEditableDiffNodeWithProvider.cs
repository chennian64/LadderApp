using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal class FileLimitEditableDiffNodeWithProvider : EditableDiffNode, IDiffGenericNodeWithProvider
{
	private IDiffGenericContentProviderBase _provider;

	public IDiffGenericContentProviderBase Provider => _provider;

	internal FileLimitEditableDiffNodeWithProvider(IDiffGenericContentProviderBase provider, object value, ConfigurationEntry eConfigurationEntry)
		: base(value, eConfigurationEntry, (IAssignmentDescription)null)
	{
		_provider = provider;
	}

	public override void AssignValue(IObject modifiableObject, object value)
	{
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		//IL_006b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0085: Unknown result type (might be due to invalid IL or missing references)
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		IFileLimit val = null;
		switch (_eConfigurationEntry)
		{
		case ConfigurationEntry.MaxRowCount:
		case ConfigurationEntry.MaxFileSize:
		case ConfigurationEntry.MaxFileSizeUnit:
			val = GetFileLimitToModify(modifiableObject);
			break;
		}
		if (val == null)
		{
			return;
		}
		switch (_eConfigurationEntry)
		{
		case ConfigurationEntry.MaxRowCount:
			if (val is ICountRecordsLimit)
			{
				((ICountRecordsLimit)val).CountRecords = (ulong)value;
			}
			break;
		case ConfigurationEntry.MaxFileSize:
			if (val is IStorageSizeLimit)
			{
				((IStorageSizeLimit)val).Size = (ulong)value;
			}
			break;
		case ConfigurationEntry.MaxFileSizeUnit:
			if (val is IStorageSizeLimit)
			{
				((IStorageSizeLimit)val).Unit = (StorageSizeUnit)value;
			}
			break;
		}
	}

	private IFileLimit GetFileLimitToModify(IObject modifiableObject)
	{
		IFileLimit result = null;
		IDiffGenericContentProviderBase provider = _provider;
		IDiffGenericSnippetProvider val = (IDiffGenericSnippetProvider)(object)((provider is IDiffGenericSnippetProvider) ? provider : null);
		if (val != null)
		{
			IDiffGenericContentProviderBase parent = val.Parent;
			IFileLimitDiffGenericContentProvider val2 = (IFileLimitDiffGenericContentProvider)(object)((parent is IFileLimitDiffGenericContentProvider) ? parent : null);
			if (val2 != null)
			{
				result = val2.GetFileLimit(modifiableObject);
			}
		}
		return result;
	}
}
