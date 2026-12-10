/***************************************************************************
 qfinternalgnssreceiver.cpp - QfInternalGnssReceiver

 ---------------------
 begin                : 22.05.2022
 copyright            : (C) 2022 by Mathieu Pellerin
 email                : mathieu at opengis dot ch
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qfinternalgnssreceiver.h"
#include "qfpositioningsource.h"

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/private/qandroidextras_p.h>
#endif

QfAbstractGnssReceiver::Capabilities QfInternalGnssReceiver::capabilities() const
{
  return QfAbstractGnssReceiver::Capabilities( QfAbstractGnssReceiver::NtripCorrection | QfAbstractGnssReceiver::Logging );
}


QfInternalGnssReceiver::QfInternalGnssReceiver( QObject *parent )
  : QfAbstractGnssReceiver( parent )
  , mGeoPositionSource( std::unique_ptr<QGeoPositionInfoSource>( QGeoPositionInfoSource::createDefaultSource( { { "desktopId", "ch.opengis.qfield" } }, nullptr ) ) )
  , mGeoSatelliteSource( std::unique_ptr<QGeoSatelliteInfoSource>( QGeoSatelliteInfoSource::createDefaultSource( { { "desktopId", "ch.opengis.qfield" } }, nullptr ) ) )
{
  if ( mGeoPositionSource )
  {
    mGeoPositionSource->setPreferredPositioningMethods( QGeoPositionInfoSource::AllPositioningMethods );
    mGeoPositionSource->setUpdateInterval( 1000 );

    connect( mGeoPositionSource.get(), &QGeoPositionInfoSource::positionUpdated, this, &QfInternalGnssReceiver::handlePositionUpdated );
    connect( mGeoPositionSource.get(), qOverload<QGeoPositionInfoSource::Error>( &QGeoPositionInfoSource::errorOccurred ), this, &QfInternalGnssReceiver::handleError );

    setSocketState( QAbstractSocket::ConnectedState );

    setValid( true );
  }

  if ( mGeoSatelliteSource )
  {
    mGeoSatelliteSource->setUpdateInterval( 1000 );

    connect( mGeoSatelliteSource.get(), &QGeoSatelliteInfoSource::satellitesInUseUpdated, this, &QfInternalGnssReceiver::handleSatellitesInUseUpdated );
    connect( mGeoSatelliteSource.get(), &QGeoSatelliteInfoSource::satellitesInViewUpdated, this, &QfInternalGnssReceiver::handleSatellitesInViewUpdated );
    connect( mGeoSatelliteSource.get(), qOverload<QGeoSatelliteInfoSource::Error>( &QGeoSatelliteInfoSource::errorOccurred ), this, &QfInternalGnssReceiver::handleSatelliteError );
  }
}

QfInternalGnssReceiver::~QfInternalGnssReceiver()
{
  disconnectDevice();
}

void QfInternalGnssReceiver::handleDisconnectDevice()
{
  if ( mGeoPositionSource )
  {
    mGeoPositionSource->stopUpdates();
    mLastGnssPositionValid = false;
    mActive = false;
  }
  if ( mGeoSatelliteSource )
  {
    mGeoSatelliteSource->stopUpdates();
    mSatelliteInformationValid = false;
  }
}

void QfInternalGnssReceiver::handleConnectDevice()
{
  if ( mGeoPositionSource )
  {
    // Capture previous satellite position capture to keep track of _new_ satellite position for this session
    mSatellitePositionReceived = false;
    const QGeoPositionInfo satellitePosition = mGeoPositionSource->lastKnownPosition( true );
    mPreconnectSatellitePositionTimestamp = satellitePosition.isValid() ? satellitePosition.timestamp() : QDateTime();

    mGeoPositionSource->startUpdates();
    mActive = true;
  }
  if ( mGeoSatelliteSource )
  {
    mGeoSatelliteSource->startUpdates();
  }
}

void QfInternalGnssReceiver::handlePositionUpdated( const QGeoPositionInfo &positionInfo )
{
  const QGeoPositionInfo satellitePosition = mGeoPositionSource ? mGeoPositionSource->lastKnownPosition( true ) : QGeoPositionInfo();
  if ( !mSatellitePositionReceived )
  {
    if ( satellitePosition.isValid()
         && ( mPreconnectSatellitePositionTimestamp.isNull() || satellitePosition.timestamp() > mPreconnectSatellitePositionTimestamp ) )
    {
      // Fresh satellite fix received during this session
      mSatellitePositionReceived = true;
    }
  }

  const QGeoPositionInfo pickedPositionInfo = mSatellitePositionReceived ? satellitePosition : positionInfo;
  if ( mLastGnssPositionValid && !pickedPositionInfo.coordinate().isValid() )
  {
    return;
  }

  bool updatePositionInformation = false;

  double latitude = mLastGnssPositionInformation.latitude();
  if ( !qgsDoubleNear( pickedPositionInfo.coordinate().latitude(), latitude ) )
  {
    latitude = pickedPositionInfo.coordinate().latitude();
    updatePositionInformation = true;
  }
  double longitude = mLastGnssPositionInformation.longitude();
  if ( !qgsDoubleNear( pickedPositionInfo.coordinate().longitude(), longitude ) )
  {
    longitude = pickedPositionInfo.coordinate().longitude();
    updatePositionInformation = true;
  }

  double antennaHeight = 0.0;
  if ( const QfPositioningSource *positioningSource = qobject_cast<QfPositioningSource *>( parent() ) )
  {
    antennaHeight = positioningSource->antennaHeight();
  }

  double elevation = mLastGnssPositionInformation.elevation();
  if ( !qgsDoubleNear( pickedPositionInfo.coordinate().altitude(), elevation ) )
  {
    elevation = pickedPositionInfo.coordinate().altitude() - antennaHeight;
    updatePositionInformation = true;
  }

  /**
   * Per Qt header documentation, the only details that are _always_ provided in an update are
   * the latitude, longitude, and elevation. Other attributes are not always served, we therefore
   * have to skip updating those until the next time they are present in an update.
   */
  std::function<double( QGeoPositionInfo::Attribute, double )> updateAttribute =
    [&pickedPositionInfo, &updatePositionInformation]( QGeoPositionInfo::Attribute attribute, double value ) -> double {
    if ( pickedPositionInfo.hasAttribute( attribute ) && !qgsDoubleNear( pickedPositionInfo.attribute( attribute ), value ) )
    {
      updatePositionInformation = true;
      return pickedPositionInfo.attribute( attribute );
    }
    return value;
  };

  const double speed = updateAttribute( QGeoPositionInfo::GroundSpeed, mLastGnssPositionInformation.speed() );
  const double direction = updateAttribute( QGeoPositionInfo::Direction, mLastGnssPositionInformation.direction() );
  const double hacc = updateAttribute( QGeoPositionInfo::HorizontalAccuracy, mLastGnssPositionInformation.hacc() );
  const double vacc = updateAttribute( QGeoPositionInfo::VerticalAccuracy, mLastGnssPositionInformation.vacc() );
  const double verticalSpeed = updateAttribute( QGeoPositionInfo::VerticalSpeed, mLastGnssPositionInformation.verticalSpeed() );
  const double magneticVariation = updateAttribute( QGeoPositionInfo::MagneticVariation, mLastGnssPositionInformation.magneticVariation() );
  if ( updatePositionInformation )
  {
    mLastGnssPositionInformation = QfGnssPositionInformation( latitude,
                                                              longitude,
                                                              elevation,
                                                              speed,
                                                              direction,
                                                              mSatellitesInfo, 0, 0, 0,
                                                              hacc,
                                                              vacc,
                                                              pickedPositionInfo.timestamp(),
                                                              QChar(), 0, -1, static_cast<int>( mSatellitesID.size() ), QChar( 'A' ), mSatellitesID, mSatelliteInformationValid,
                                                              verticalSpeed,
                                                              magneticVariation,
                                                              0, mGeoPositionSource->sourceName() );
    emit lastGnssPositionInformationChanged( mLastGnssPositionInformation );

    // Emit GGA for NTRIP forwarding (VRS/RTCMAVRSX mountpoints need GGA uplink)
    if ( pickedPositionInfo.coordinate().isValid() )
    {
      // GGA: \$GPGGA,time,lat,N/S,lon,E/W,quality,sats,HDOP,alt,M,geoid,M,*checksum
      const QString timeStr = pickedPositionInfo.timestamp().toString( "hhmmsszzz" );
      const QString latStr = QString::number( qAbs( pickedPositionInfo.coordinate().latitude() ), 'f', 7 );
      const QChar latHemi = pickedPositionInfo.coordinate().latitude() >= 0 ? QChar( 'N' ) : QChar( 'S' );
      const QString lonStr = QString::number( qAbs( pickedPositionInfo.coordinate().longitude() ), 'f', 7 );
      const QChar lonHemi = pickedPositionInfo.coordinate().longitude() >= 0 ? QChar( 'E' ) : QChar( 'W' );
      const QString satsStr = QString::number( mSatellitesID.size() );
      const QString altStr = QString::number( pickedPositionInfo.coordinate().altitude(), 'f', 1 );
      const QString ggaBody = QString( "$GPGGA,%1,%2,%3,%4,%5,4,%6,0.90,%7,M,0.0,M" )
          .arg( timeStr, latStr ).arg( latHemi ).arg( lonStr ).arg( lonHemi )
          .arg( satsStr ).arg( altStr );
      // NMEA checksum: XOR of all bytes between \$ and *
      uint checksum = 0;
      for ( int i = 1; i < ggaBody.size(); ++i )
        checksum ^= static_cast<uint>( ggaBody.at( i ).unicode() );
      const QString gga = ggaBody + QString( "*%1" ).arg( checksum, 2, 16, QChar( '0' ) ).toUpper();
      emit nmeaSentenceReceived( gga );
    }
  }
}

void QfInternalGnssReceiver::handleSatellitesInUseUpdated( const QList<QGeoSatelliteInfo> &satellites )
{
  if ( satellites.isEmpty() )
    return;

  QList<int> satellitesID;
  for ( const QGeoSatelliteInfo &satellite : satellites )
  {
    satellitesID << satellite.satelliteIdentifier();
  }
  if ( mSatellitesID != satellitesID )
  {
    mSatelliteInformationValid = true;
    mSatellitesID = satellitesID;

    for ( QgsSatelliteInfo &satelliteInfo : mSatellitesInfo ) // Not const as items modified in loop
    {
      satelliteInfo.inUse = mSatellitesID.contains( satelliteInfo.id );
    }

    if ( mLastGnssPositionValid )
    {
      mLastGnssPositionInformation = QfGnssPositionInformation( mLastGnssPositionInformation.latitude(),
                                                                mLastGnssPositionInformation.longitude(),
                                                                mLastGnssPositionInformation.elevation(),
                                                                mLastGnssPositionInformation.speed(),
                                                                mLastGnssPositionInformation.direction(),
                                                                mSatellitesInfo, 0, 0, 0,
                                                                mLastGnssPositionInformation.hacc(),
                                                                mLastGnssPositionInformation.vacc(),
                                                                mLastGnssPositionInformation.utcDateTime(),
                                                                QChar(), 0, -1, static_cast<int>( mSatellitesID.size() ), QChar( 'A' ), mSatellitesID, mSatelliteInformationValid,
                                                                mLastGnssPositionInformation.verticalSpeed(),
                                                                mLastGnssPositionInformation.magneticVariation(),
                                                                0, mGeoPositionSource->sourceName() );
      emit lastGnssPositionInformationChanged( mLastGnssPositionInformation );
    }
  }
}

void QfInternalGnssReceiver::handleSatellitesInViewUpdated( const QList<QGeoSatelliteInfo> &satellites )
{
  if ( satellites.isEmpty() )
    return;

  mSatellitesInfo.clear();
  for ( const QGeoSatelliteInfo &satellite : satellites )
  {
    QgsSatelliteInfo satelliteInfo;
    satelliteInfo.elevation = satellite.hasAttribute( QGeoSatelliteInfo::Elevation )
                                ? satellite.attribute( QGeoSatelliteInfo::Elevation )
                                : std::numeric_limits<double>::quiet_NaN();
    satelliteInfo.azimuth = satellite.hasAttribute( QGeoSatelliteInfo::Azimuth )
                              ? satellite.attribute( QGeoSatelliteInfo::Azimuth )
                              : std::numeric_limits<double>::quiet_NaN();
    satelliteInfo.id = satellite.satelliteIdentifier();
    satelliteInfo.signal = satellite.signalStrength();
    satelliteInfo.inUse = mSatellitesID.contains( satellite.satelliteIdentifier() );
    mSatellitesInfo << satelliteInfo;
  }
}

void QfInternalGnssReceiver::onCorrectionDataReceived( const QByteArray &data )
{
#ifdef Q_OS_ANDROID
  // Feed RTCM corrections to the software RTK engine via JNI
  {
    jint ret = QJniObject::callStaticMethod<jint>( "cn/zpyzs/rtkapp/RtkEngineNative", "inputRtcm", "([BI)I",
        data.constData(), static_cast<jint>( data.size() ) );
    Q_UNUSED( ret );
  }
#else
  // Non-Android: log and ignore (no software RTK engine)
  Q_UNUSED( data );
#endif
}

void QfInternalGnssReceiver::handleError( QGeoPositionInfoSource::Error positioningError )
{
  switch ( positioningError )
  {
    case QGeoPositionInfoSource::AccessError:
    case QGeoPositionInfoSource::ClosedError:
    {
      qDebug() << positioningError;
      break;
    }

    case QGeoPositionInfoSource::UnknownSourceError:
    case QGeoPositionInfoSource::UpdateTimeoutError:
    case QGeoPositionInfoSource::NoError:
    {
      break;
    }
  }

  return;
}

void QfInternalGnssReceiver::handleSatelliteError( QGeoSatelliteInfoSource::Error satelliteError )
{
  switch ( satelliteError )
  {
    case QGeoSatelliteInfoSource::AccessError:
    {
      qDebug() << satelliteError;
      break;
    }

    case QGeoSatelliteInfoSource::ClosedError:
    {
      qDebug() << satelliteError;
      mSatelliteInformationValid = false;
      mSatellitesID.clear();
      mSatellitesInfo.clear();
    }

    case QGeoSatelliteInfoSource::UnknownSourceError:
    case QGeoSatelliteInfoSource::UpdateTimeoutError:
    case QGeoSatelliteInfoSource::NoError:
    {
      break;
    }
  }

  return;
}
