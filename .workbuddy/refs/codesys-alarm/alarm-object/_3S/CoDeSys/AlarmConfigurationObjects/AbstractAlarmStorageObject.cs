using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class AbstractAlarmStorageObject : AlarmConfigurationChildObject, IDatabaseFileAlarmStorageObject, IAlarmStorageObject, IObject, IGenericObject, IArchivable, ICloneable, IComparable, IDatabaseFileRuntimeStorage, IRuntimeStorage
{
	[DefaultSerialization("SubDirectory")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stSubDirectory;

	[DefaultSerialization("Limit")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected IFileLimit _fileLimit = (IFileLimit)(object)new NoLimit();

	[DefaultSerialization("CircularBuffer")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bCircularBuffer;

	public abstract Guid Namespace { get; }

	public string SubDirectory
	{
		get
		{
			return _stSubDirectory;
		}
		set
		{
			_stSubDirectory = value;
		}
	}

	public IFileLimit FileLimit
	{
		get
		{
			return _fileLimit;
		}
		set
		{
			_fileLimit = value;
		}
	}

	public bool CircularBuffer
	{
		get
		{
			return _bCircularBuffer;
		}
		set
		{
			_bCircularBuffer = value;
		}
	}

	protected void Copy(AbstractAlarmStorageObject source, AbstractAlarmStorageObject target)
	{
		target._stSubDirectory = source._stSubDirectory;
		target._fileLimit = source._fileLimit;
		target._bCircularBuffer = source._bCircularBuffer;
	}
}
